#pragma once
#include "city-lights.hpp"
#include "spindle-state.hpp"
#include <cstring>

namespace peri::metropolis {
// A narrow packet typically remains in one interpolation square at
// each of the four lighting scales. Broadcast those corners while
// retaining each receiver's own position, normal, range and lamp mix.
// The scalar reference handles mixed squares and municipal boundaries.
struct MunicipalReturn {
    using D=double __attribute__((vector_size(sizeof(F))));
    using H=float __attribute__((vector_size(sizeof(F)/2)));
    static D extend(H v){return __builtin_convertvector(v,D);}
    static H narrow(D v){return __builtin_convertvector(v,H);}
    static D clamp(D x,double a,double b){
        return _mm512_min_pd(_mm512_set1_pd(b),_mm512_max_pd(_mm512_set1_pd(a),x));
    }
    struct Cell {
        int n,a,b;
        const CityPower* corners;
        double radius;
    };
    static bool sample(const Municipal& data,const Watch& lamps,V p,F ny,F t,
                       bool resolved,bool surfaceOnly,V& result){
        F r2=sq(p.x)+sq(p.z);
        // The last valid level-zero overlap is at over 1429 metres.
        // Leave mixed and high receivers on the unrestricted path.
        if(!all((r2<32199.f*32199.f)&(p.y<1300.f)))return false;
        const bool low=all(p.y+r2*float(.5/spindle::sea)<25.99f);
        const int first=resolved&&all(t<65.f)?1:0;
        Cell cells[4];
        for(int i=first;i<4;++i){
            int n=Municipal::N>>(2*i);
            double radius=Municipal::extent/n;
            int a=int(std::floor(double(p.x.v[0])/radius+.5*n-.5));
            int b=int(std::floor(double(p.z.v[0])/radius+.5*n-.5));
            if(a<0||b<0||a+1>=n||b+1>=n)return false;
            float x=float((a+.5-.5*n)*radius),z=float((b+.5-.5*n)*radius);
            if(!all((p.x>x)&(p.x<x+float(radius))&(p.z>z)&(p.z<z+float(radius))))return false;
            cells[i]={n,a,b,&data.mip[2*i][b*n+a],radius};
        }
        const D one=_mm512_set1_pd(1.);
        // Projection and RGB reduction use doubles. The four physical
        // power channels accumulate rounded float weights in original
        // level and corner order, exactly as in CityPower::add.
        for(int half=0;half<2;++half){
            auto read=[&](const F& v){
                H h;
                std::memcpy(&h,reinterpret_cast<const char*>(&v)+half*sizeof(H),sizeof(H));
                return extend(h);
            };
            const D x=read(p.x),z=read(p.z),distance=read(t);
            D h{};
            if(!low)h=clamp(read(p.y)+.5*(x*x+z*z)/spindle::sea-26.,0.,1400.);
            H home{},work{},walk{},service{};
            for(int i=first;i<4;++i){
                auto& cell=cells[i];
                double r=cell.radius;
                D u=x/r+.5*cell.n-.5,v=z/r+.5*cell.n-.5;
                D left=1.-(u-double(cell.a)),right=1.-(double(cell.a+1)-u);
                D lower=1.-(v-double(cell.b)),upper=1.-(double(cell.b+1)-v);
                D f=one*Municipal::fraction[i];
                if(!low)f*=one/(1.+h*h/(r*r));
                if(i==0&&resolved)f*=1.-clamp((96.-distance)/31.,0.,1.);
                f/=r*r;
                auto add=[&](const CityPower& s,H w){
                    home+=s.home*w;work+=s.work*w;walk+=s.walk*w;service+=s.service*w;
                };
                const auto* c=cell.corners;
                add(c[0],narrow(f*lower*left));
                add(c[1],narrow(f*lower*right));
                add(c[cell.n],narrow(f*upper*left));
                add(c[cell.n+1],narrow(f*upper*right));
            }
            D w=double(lamps.twilight)*(extend(home*lamps.homes)+.63*extend(service)*double(lamps.shops))+
                .68*extend(walk)*double(lamps.night);
            D c=double(lamps.twilight)*(extend(work*lamps.work)+.37*extend(service)*double(lamps.shops))+
                .32*extend(walk)*double(lamps.night);
            D red=w+.712*c,green=.594*w+.881*c,blue=.296*w+c;
            D gain=clamp(.24-.125*read(ny),.09,.34);
            if(!surfaceOnly)gain+=.16*(distance/(distance+680.));
            gain/=1.+.62*(red+green+blue);
            auto put=[&](F& out,H value){
                std::memcpy(reinterpret_cast<char*>(&out)+half*sizeof(H),&value,sizeof(H));
            };
            put(result.x,narrow(red*gain));
            put(result.y,narrow(green*gain));
            put(result.z,narrow(blue*gain));
        }
        return true;
    }
};
}
