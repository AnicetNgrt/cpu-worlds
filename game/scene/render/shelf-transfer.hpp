#pragma once
// Included in peri::geo::littoral, after the incident phase functions.
// At a distant shoreline the full local pressure chart is unavailable.
// Keep the measured depth and gradient, freeze that tangent bed, and
// separate the component of each incoming harmonic parallel to the
// isobaths. The 2-D finite-depth equation then has just one spatial
// dimension. Solve it once for all pilots and epochs. Store H such that
// the surface height is Re{H exp(i (k.x - omega.t))}.
struct Shelf {
    static constexpr int lengths=192,waterline=24,slopes=7,directions=7,pad=32;
    static constexpr float spacing=1.f/16.f,power=.75f;
    static constexpr int increment[slopes]={0,1,2,4,8,16,24};
    static constexpr int plane=directions*lengths,layer=slopes*plane;
    static constexpr float units=8192.f;
    alignas(64) int coefficient[2*layer];
    alignas(64) int dispersion[2*lengths];
    // The correction carries the leading variation with the transverse
    // wave number as the direction of local gravity rotates on the globe.
    struct Line {
        alignas(64) float real[lengths+2*pad],imag[lengths+2*pad];
    };
    static int pack(float x,float y){
        auto word=[](float q){return unsigned(std::clamp(int(32768.5f+units*q),0,65535));};
        return int(word(x)|(word(y)<<16));
    }
    inline static void solve(Line& result,int band,int rise,double heading,double projection){
        using namespace shoal;
        const auto& wave=seaModes[modes[band]];
        const double rate=wave.rate*dt*tau;
        const double k=wave.frequency*dx*tau*std::sqrt(projection);
        const float u=float(std::cos(k*heading)),v=float(std::sin(k*heading));
        const float across=float(2.*std::cos(k*std::sqrt(std::max(0.,1.-heading*heading)))-2.);
        alignas(64) float toDry[lengths],toWet[lengths],tangent[lengths];
        alignas(64) float gain[lengths],free[lengths],force[lengths];
        Line history[3];
        Line* old=history,*now=history+1,*next=history+2;
        auto at=[](int p){return Column((std::clamp(p,0,lengths-1)-waterline)*spacing);};
        auto face=[](float a,float b){return 2.f*a*b/(a+b);};
        const float x0=float(std::cos((steps+1)*rate)),y0=float(std::sin((steps+1)*rate));
        const float x1=float(std::cos(steps*rate)),y1=float(std::sin(steps*rate));
        for(int p=0;p<lengths;++p){
            auto m=at(p);
            toDry[p]=face(m.flux,at(p-rise).flux);
            toWet[p]=face(m.flux,at(p+rise).flux);
            tangent[p]=m.flux*across;
            gain[p]=m.gain;free[p]=1.f-m.drag;force[p]=m.force;
            float w=std::min(1.f,m.force*2.966f);
            old->real[p+pad]=w*x0;old->imag[p+pad]=w*y0;
            now->real[p+pad]=w*x1;now->imag[p+pad]=w*y1;
        }
        for(int t=steps-1;t>=0;--t){
            float re=float(std::cos(rate*t)),im=float(std::sin(rate*t));
            const float* xr=now->real+pad;
            const float* yi=now->imag+pad;
            for(int j=0;j<rise;++j){
                now->real[pad-j-1]=xr[0];now->imag[pad-j-1]=yi[0];
                now->real[pad+lengths+j]=xr[lengths-1];now->imag[pad+lengths+j]=yi[lengths-1];
            }
            // Neighbour factors exp(+-i k.dx) retain the sign of the
            // incident wave travelling up or down this particular beach.
            #pragma omp simd
            for(int p=0;p<lengths;++p){
                float x=xr[p],y=yi[p];
                float a=xr[p-rise],b=yi[p-rise],c=xr[p+rise],d=yi[p+rise];
                float lapX=toDry[p]*((a*u+b*v)-x)+toWet[p]*((c*u-d*v)-x)+tangent[p]*x;
                float lapY=toDry[p]*((b*u-a*v)-y)+toWet[p]*((d*u+c*v)-y)+tangent[p]*y;
                float dx=x+free[p]*(x-old->real[p+pad])+lapX;
                float dy=y+free[p]*(y-old->imag[p+pad])+lapY;
                next->real[p+pad]=gain[p]*dx+force[p]*re;
                next->imag[p+pad]=gain[p]*dy+force[p]*im;
            }
            auto* retired=old;old=now;now=next;next=retired;
        }
        std::copy_n(now->real+pad,lengths,result.real);
        std::copy_n(now->imag+pad,lengths,result.imag);
    }
    Shelf(){
        for(int band=0;band<2;++band){
            Line flow,rest;
            for(int j=0;j<slopes;++j)for(int r=0;r<directions;++r){
                const int rise=increment[j];
                const double heading=2.*r/(directions-1)-1.;
                solve(flow,band,rise,heading,power);
                int* out=coefficient+band*layer+j*plane+r*lengths;
                const auto& wave=seaModes[shoal::modes[band]];
                const double k=shoal::tau*wave.frequency*std::sqrt(power);
                const float along=float(k*heading);
                const float u=std::cos(along*shoal::dx),v=std::sin(along*shoal::dx);
                const float cross=.75f+.25f*float(std::cos(k*shoal::dx*std::sqrt(1.-heading*heading)));
                // Reconstruct H and its spatial derivative over the same
                // quadratic footprint as the two-dimensional solver. A
                // bare derivative of H with depth aliases the dry sill.
                // Store only the part of the slope induced by the bed.
                for(int p=0;p<lengths;++p){
                    int a=std::max(0,p-rise),b=std::min(lengths-1,p+rise);
                    float ax=u*flow.real[a]+v*flow.imag[a],ay=u*flow.imag[a]-v*flow.real[a];
                    float bx=u*flow.real[b]-v*flow.imag[b],by=u*flow.imag[b]+v*flow.real[b];
                    float x=cross*(.75f*flow.real[p]+.125f*(ax+bx));
                    float y=cross*(.75f*flow.imag[p]+.125f*(ay+by));
                    float gx=cross*(bx-ax)*(.5f/shoal::dx)+along*y;
                    float gy=cross*(by-ay)*(.5f/shoal::dx)-along*x;
                    auto byte=[](float q,float scale){return unsigned(std::clamp(int(128.5f+scale*q),0,255));};
                    out[p]=int(byte(x,46.f)|(byte(y,46.f)<<8)|
                        (byte(rise?gx:0,96.f)<<16)|(byte(rise?gy:0,96.f)<<24));
                }
            }
            solve(rest,band,0,0.,0.);
            solve(flow,band,0,0.,1.);
            for(int p=0;p<lengths;++p)
                dispersion[band*lengths+p]=pack(flow.real[p]-rest.real[p],flow.imag[p]-rest.imag[p]);
        }
    }
    static const Shelf& bank(){static const Shelf s;return s;}
    struct Pair { F x,y; };
    static inline Pair gather(const int* base,I offset){
#ifdef __AVX512F__
        I k=_mm512_i32gather_epi32(offset,base,4);
#else
        I k=_mm512_i32gather_epi32(base,offset,4);
#endif
        return {(toF(shr(muli(k,65536),16))-32768.f)*(1.f/units),
                (toF(shr(k,16))-32768.f)*(1.f/units)};
    }
    struct Front{F x,y,du,dv;};
    inline static Front tap(const int* base,I offset){
#ifdef __AVX512F__
        I k=_mm512_i32gather_epi32(offset,base,4);
#else
        I k=_mm512_i32gather_epi32(base,offset,4);
#endif
        return {toF(shr(muli(k,16777216),24)),toF(shr(muli(k,65536),24)),
                toF(shr(muli(k,256),24)),toF(shr(k,24))};
    }
    inline static Front interpolate(const int* base,I at,F x,F y,F z){
        // Tetrahedral interpolation on the depth, grade, incidence
        // cube. Four samples determine all pressure and slope channels.
        // Ties use a consistent sorting order on both sides of a face.
        F u=hi(x,y),v=lo(x,y);
        F high=hi(u,z),mid=hi(v,lo(u,z)),low=lo(v,z);
        F first=sel(z>u,float(lengths),sel(y>x,float(plane),1.f));
        F last=sel(v>z,float(lengths),sel(y>x,1.f,float(plane)));
        constexpr int end=plane+lengths+1;
        Front a=tap(base,at),b=tap(base,addi(at,toI(first)));
        Front c=tap(base,addi(at,toI(float(end)-last))),d=tap(base+end,at);
        auto part=[&](F p,F q,F r,F s){
            return (p-128.f)+high*(q-p)+mid*(r-q)+low*(s-r);
        };
        return {part(a.x,b.x,c.x,d.x)*(1.f/46),part(a.y,b.y,c.y,d.y)*(1.f/46),
                part(a.du,b.du,c.du,d.du)*(1.f/96),part(a.dv,b.dv,c.dv,d.dv)*(1.f/96)};
    }
    inline shoal::Wave evaluate(const Frame& f,V p,V n,F depth,V bed)const{
        V gradient=bed-n*dot(n,bed);
        F slope=sqrtF(hi(1.e-12f,dot(gradient,gradient)));
        F t=slope*(shoal::dx/spacing);
        // Bins at 0,1,2,4,8,16,24 depth samples per horizontal cell.
        F rise=lo(lo(t,1.f+.5f*t),lo(2.f+.25f*t,3.f+.125f*t));
        F j=lo(5.f,floorF(rise)),grade=sat(rise-j);
        F local=hi(0.f,lo(float(lengths-1),depth*(1.f/spacing)+float(waterline)));
        F ix=lo(float(lengths-2),floorF(local)),fraction=local-ix;
        F inv=1.f/slope;
        F along=(.5f*float(directions-1)/std::sqrt(power))*inv;
        F clear=smooth(.15f,.15f+1.f/1.17f,depth);
        I level=toI(ix);
        shoal::Wave h{0,0,V(0)};
        for(int band=0;band<2;++band){
            const int i=shoal::modes[band];
            const auto& wave=seaModes[i];
            V axis(wave.axis);
            F vertical=dot(axis,n);
            V k=axis-n*vertical;
            F heading=hi(0.f,lo(float(directions-1),float(directions-1)*.5f-dot(gradient,k)*along));
            F r=lo(float(directions-2),floorF(heading));
            I address=toI(ix+j*float(plane)+r*float(lengths));
            auto c=interpolate(coefficient+band*layer,address,fraction,grade,heading-r);
            const int* adjust=dispersion+band*lengths;
            Pair a=gather(adjust,level),b=gather(adjust+1,level);
            F w=(1.f-power-sq(vertical))*clear;
            Pair response{c.x+w*mix(a.x,b.x,fraction),c.y+w*mix(a.y,b.y,fraction)};
            F theta=phase(f,i,p);
            const float amplitude=band?.151f:.242f;
            F x=amplitude*sinus(.25f-absF(theta)),y=amplitude*sinus(theta);
            F quadrature=y*response.x+x*response.y;
            h.height=h.height+(x*response.x-y*response.y);
            h.velocity=h.velocity+quadrature*float(wave.rate*shoal::tau);
            F dh=(c.du*x-c.dv*y)*inv;
            h.gradient=h.gradient-k*(float(wave.frequency*shoal::tau)*quadrature)-gradient*dh;
        }
        return h;
    }
};
inline shoal::Wave shelfWave(const Frame& f,V p,V n,F delta,V bed){
    return Shelf::bank().evaluate(f,p,n,-delta,bed);
}
