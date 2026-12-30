#pragma once
// The detector integrates a finite patch of an advected flow. Take
// the orientation-averaged second moment of its two tangent edges.
// An isotropic box with width sqrt(2/3) times the projected pixel
// gives the same covariance in the planet-fixed noise frame.
namespace bubbleCone {
struct Axis {
    F loWeight,hiWeight,loSlope,hiSlope;
    Axis(F q,F half,F recip){
        // Integrate the compact cubic between the box edges. For
        // samples entirely inside one interval, use the polynomial
        // average directly to retain precision at short distances.
        auto side=[&](F s,F& weight,F& slope){
            F d=s+half;
            d=hi(0.f,d);
            weight=sel(s>half,ease(s)+sq(half)*(1.f-2.f*s),
                               cube(d)*(1.f-.5f*d)*recip);
            slope=sel(s>half,6.f*s*(1.f-s)-2.f*sq(half),ease(d)*recip);
        };
        side(-q,loWeight,loSlope);side(q,hiWeight,hiSlope);
    }
    inline F project(F left,F middle,F right)const{
        return middle+(left-middle)*loWeight+(right-middle)*hiWeight;
    }
    inline F diff(F left,F middle,F right)const{
        return (middle-left)*loSlope+(right-middle)*hiSlope;
    }
};
struct Lens {
    F q,diameter,gate,tail;
    Lens(F width,const Stratum& s,F enabled){
        q=width*s.scale;
        diameter=lo(1.f,hi(.011f,.81649658f*q));
        gate=enabled*smooth(.081f,.208f,q);
        tail=smooth(2.16f,1.024f,q);
    }
    F valuePower()const{
        F x=diameter;
        return 1.f+sq(x)*((-7.f/26.f)+sq(x)*((7.f/78.f)+x*((-1.f/52.f)+x*((-1.f/104.f)+x*(1.f/312.f)))));
    }
    F slopePower()const{
        F x=diameter;
        return 1.f+sq(x)*((-5.f/6.f)+x*(.25f+x*((1.f/6.f)-x*(1.f/14.f))));
    }
    // The following two terms are exact integrals of the squared
    // normalized basis and derivative over uniform lattice phase.
    F retainedGradient()const{return sq(valuePower())*slopePower();}
    F retainedSignal()const{return cube(valuePower());}
    template<bool grad>
    __attribute__((noinline)) Wave measure(const Frame& f,int j,V p,uint32_t salt,F phase=0.f,F qphase=0.f)const{
        const auto& s=f.layers[j];
        F warp=-f.layers[j-1].origin;
        F u=dot(V(s.axisU),p)+s.phaseX+.391f*warp;
        F v=dot(V(s.axisV),p)+s.phaseY-.277f*warp;
        F w=dot(V(s.axisW),p)+s.phaseZ+.197f*warp;
        F i=floorF(u+.5f),k=floorF(v+.5f),l=floorF(w+.5f);
        F half=diameter*.5f,recip=1.f/diameter;
        Axis x(u-i,half,recip),y(v-k,half,recip),z(w-l,half,recip);
        uint32_t first=uint32_t(s.salt)+salt-uint32_t(pitchX)-uint32_t(pitchY)-uint32_t(pitchZ);
        I key=addi(addi(muli(toI(i),pitchX),muli(toI(k),pitchY)),addi(muli(toI(l),pitchZ),ivec(int32_t(first))));
        auto src=[&](I key){
            if constexpr(grad)return corner(key)*phase+corner(addi(key,ivec(0x749afae1u)))*qphase;
            else return corner(key);
        };
        struct Row { F a,g; };
        struct Sheet { F a,g,h; };
        auto row=[&](I addr){
            F a=src(addr);
            addr=addi(addr,ivec(pitchX));
            F b=src(addr),c=src(addi(addr,ivec(pitchX)));
            return Row{x.project(a,b,c),grad?x.diff(a,b,c):F(0)};
        };
        auto sheet=[&](I addr){
            Row a=row(addr);
            addr=addi(addr,ivec(pitchY));
            Row b=row(addr),c=row(addi(addr,ivec(pitchY)));
            return Sheet{y.project(a.a,b.a,c.a),grad?y.project(a.g,b.g,c.g):F(0),grad?y.diff(a.a,b.a,c.a):F(0)};
        };
        Sheet a=sheet(key);
        key=addi(key,ivec(pitchZ));
        Sheet b=sheet(key),c=sheet(addi(key,ivec(pitchZ)));
        return {grad?F(0):z.project(a.a,b.a,c.a),grad?z.project(a.g,b.g,c.g):F(0),
                 grad?z.project(a.h,b.h,c.h):F(0),grad?z.diff(a.a,b.a,c.a):F(0),F(0)};
    }
};
}
