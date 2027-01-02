#pragma once
#include <cstddef>
#include <cstdint>

// A level describes the same field on twice the support in each axis.
// Inputs are additive quantities: areas, premultiplied linear power,
// extinction, or mass. Classify a surface before integrating, and divide
// by covered area only after retrieval. No level has a second source.
namespace peri::footprint {
// The interpolation parameter of a dyadic (or gapped) pair is fixed by
// the second moment of the requested footprint. Widths are relative to
// one source cell. Interpolating log(width) instead overweights the large
// kernel. Clamp only at the two ends of the interval, never by distance.
template<unsigned Small=1,unsigned Large=2,class T>
constexpr T phase(T squareWidth){
    static_assert(Small>0&&Small<Large);
    return (squareWidth-float(Small*Small))*(1.f/float(Large*Large-Small*Small));
}

// A box of n equally spaced samples adds (n²-1)/12 to the variance of a
// single sample. Bilinear reconstruction between adjacent boxes contributes
// n²/6 more, on average over the sample phase. Relative to the reconstructed
// leaf, matching a squared support W² therefore requires 3(n²-1)=W²-1.
template<class T> constexpr T bilinearSupport(T squareWidth){
    return 1.f+(squareWidth-1.f)*(1.f/3.f);
}

template<class T> constexpr T sum(T a,T b,T c,T d){
    return (a+b)+(c+d);
}
template<class T> constexpr T mean(T a,T b,T c,T d){
    return sum(a,b,c,d)*.25f;
}
// Premultiplied linear radiance and the fraction of background light
// transmitted along this ray. An empty child has zero power and unit
// transmission. Do the depth ordering in the child, then reduce. Applying
// mean transmission to the mean of a different layer loses their covariance.
template<class Colour,class Scalar,class Transmission=Scalar> struct Layer {
    Colour power;
    Transmission clear;
    constexpr Colour apply(const Colour& below)const{return power+below*clear;}
    constexpr Layer over(const Layer& below)const{return {apply(below.power),clear*below.clear};}
    constexpr Layer operator+(const Layer& rhs)const{return {power+rhs.power,clear+rhs.clear};}
    constexpr Layer weighted(Scalar area)const{return {power*area,clear*area};}
    constexpr Layer operator*(Scalar area)const{return weighted(area);}
};

// Carry the area as well as the numerator across levels. For example, the
// children of a perspective pixel or a cube face have unequal solid angles.
// Empty or occluded detail still owns its share of the parent footprint.
template<class T,class Scalar> struct Integral {
    T total;
    Scalar area;
    constexpr Integral operator+(const Integral& rhs)const{return {total+rhs.total,area+rhs.area};}
    constexpr Integral operator*(Scalar w)const{return {total*w,area*w};}
    constexpr T value()const{return total*(Scalar(1)/area);}
};
template<class T,class Scalar> constexpr Integral<T,Scalar> integrate(const T& value,Scalar area){
    return {value*area,area};
}

// A footprint is also an interval in ray depth. A source may be outside
// the eye frustum and still overlap a light, reflection or scattering ray.
// Bounds are expressed in the chart of the query, including its aperture.
// An uncertain bound overlaps. Touching and zero-width sources survive.
template<class T> struct Bounds {
    T left,top,right,bottom,nearDepth,farDepth;
    constexpr bool overlaps(const Bounds& q)const{
        return !(right<q.left||q.right<left||bottom<q.top||q.bottom<top||
                 farDepth<q.nearDepth||q.farDepth<nearDepth);
    }
    constexpr Bounds joined(const Bounds& q)const{
        return {lower(left,q.left),lower(top,q.top),upper(right,q.right),upper(bottom,q.bottom),
                lower(nearDepth,q.nearDepth),upper(farDepth,q.farDepth)};
    }
private:
    // Preserve an unknown endpoint through every ancestor.
    static constexpr T lower(T a,T b){return a<=b?a:b<a?b:a+b;}
    static constexpr T upper(T a,T b){return a>=b?a:b>a?b:a+b;}
};

// Cut the same support at any scale. A child may describe glass, a surface,
// participating matter, or an emitter with unit transmission. Trace overlapping
// paths in depth order with Layer::over *before* adding distinct ray areas.
// A parent has no independent pigment, normal, threshold or material table.
template<class Moment,class T,class Transmission=T> struct Cluster {
    using Response=Layer<Moment,T,Transmission>;
    Bounds<T> bounds;
    Integral<Response,T> measure;
    static constexpr Cluster leaf(Bounds<T> support,Response path,T solidAngle){
        return {support,integrate(path,solidAngle)};
    }
    constexpr Cluster operator+(const Cluster& b)const{
        return {bounds.joined(b.bounds),measure+b.measure};
    }
    constexpr Response value()const{return measure.value();}
};

// A missing summary has a different meaning from an empty footprint.
// Reduce a partition from its leaves on a cache miss. The source owns
// the partition: an unrecognised/new leaf still runs the exact evaluator.
// A stored reduction can only answer the same version of this query.
// Read and make use the same spatial order for floating-point reproducibility.
template<class Node,class Source> inline auto resolve(const Node& node,Source& source)
    -> decltype(source.trace(node)){
    const auto n=source.children(node);
    if(!n)return source.trace(node);
    if(const auto* measured=source.lookup(node))return *measured;
    auto total=resolve(source.child(node,0),source);
    for(decltype(+n) i=1;i<n;i++)total=total+resolve(source.child(node,i),source);
    source.publish(node,total);
    return total;
}

// Pixel or material coordinates. The four children partition the parent's
// exact support. Index order matches reduce(). Pass the same leaf evaluator
// down the hierarchy so a new material never needs a companion far shader.
template<class Scalar> struct Square {
    Scalar x,y,side;
    constexpr Square child(unsigned i)const{
        const Scalar s=side*.5f;
        return {x+s*((i&1)?.5f:-.5f),y+s*((i&2)?.5f:-.5f),s};
    }
    template<class Read> constexpr auto sumOf(Read&& read)const{
        return sum(read(child(0)),read(child(1)),read(child(2)),read(child(3)));
    }
    template<class Read> constexpr auto meanOf(Read&& read)const{
        return sumOf(read)*.25f;
    }
};

// Row-major coordinates of all complete 2 by 2 boxes. The caller owns
// the storage, including any pitch, boundary extension and packing.
template<bool IntegralCells=false,class Read,class Write> inline void reduce(int width,int height,Read read,Write write){
    for(int y=0;y<height;y+=2)for(int x=0;x<width;x+=2)
        if constexpr(IntegralCells)
            write(x/2,y/2,sum(read(x,y),read(x+1,y),read(x,y+1),read(x+1,y+1)));
        else
            write(x/2,y/2,mean(read(x,y),read(x+1,y),read(x,y+1),read(x+1,y+1)));
}

// A complete dyadic hierarchy. There is intentionally no callback for
// shading a parent. The source supplies only unit cells of the current
// world. Every generated level consumes the previous one, with no
// quantisation between reductions. The output excludes the source level.
// The caller owns the backing array, e.g. one for each immutable snapshot.
template<unsigned Width> struct Parents {
    static_assert(Width>=2 && !(Width&(Width-1)));
    static constexpr int levels=__builtin_ctz(Width);
    static constexpr size_t count=(size_t(Width)*Width-1)/3;
    // A level number is the log2 of the support in unit cells.
    static constexpr size_t offset(int level){
        const size_t n=Width>>(level-1);
        return (size_t(Width)*Width-n*n)/3;
    }
    // Average samples on a uniform grid. For unequal or partially
    // observed areas, collect their integrals all the way to the root.
    template<class T,class Leaf> static void build(T* out,Leaf leaf){fold<false>(out,leaf);}
    template<class T,class Leaf> static void collect(T* out,Leaf leaf){fold<true>(out,leaf);}
private:
    template<bool Area,class T,class Leaf> static void fold(T* out,Leaf& leaf){
        reduce<Area>(Width,Width,leaf,[&](int x,int y,const T& a){out[y*(Width/2)+x]=a;});
        for(int level=1;level<levels;level++){
            const int n=Width>>level;
            const auto* children=out+offset(level);
            auto* parents=out+offset(level+1);
            reduce<Area>(n,n,[&](int x,int y){return children[y*n+x];},
                       [&](int x,int y,const T& a){parents[y*(n/2)+x]=a;});
        }
    }
};

// Exact areas of four byte fields on a 2:1 grid. Channel 0 has twice
// the resolution along each axis. A word at the first level still fits
// in a single gather: keep the low two bits separately. For deeper
// levels store integer sums only. No rounded value feeds a parent.
template<unsigned Width> struct Field {
    static_assert(Width>=4 && Width<=4096 && !(Width&(Width-1)));
    static constexpr int levels=__builtin_ctz(Width);
    static constexpr size_t count(int k){return size_t(Width>>k)*(Width>>k)/2;}
    static constexpr size_t words(int k){
        // Extra padding for a four-byte gather starting at the last byte.
        return k==0 ? count(0)+(count(0)+3)/4+1 : count(k)*(k<=3?2:4);
    }
    static constexpr size_t space=[]{
        size_t n=0;
        for(int k=0;k<levels;++k)n+=words(k);
        return n;
    }();
    // A total represents 4^(k+1) samples, at most 255 * 4096^2.
    static constexpr float weight(int k){return 1.f/float(4u<<(2*k));}
    struct Total {
        uint32_t a,b,c,d;
        constexpr Total operator+(Total q)const{return {a+q.a,b+q.b,c+q.c,d+q.d};}
    };
    static inline Total read(const uint32_t* p,int k,size_t i){
        const size_t n=count(k);
        const uint32_t q=p[i];
        if(!k)return {4*(q&255)+reinterpret_cast<const uint8_t*>(p+n)[i],
                      4*((q>>8)&255),4*((q>>16)&255),4*(q>>24)};
        if(k<=3)return {q&65535,q>>16,p[n+i]&65535,p[n+i]>>16};
        return {q,p[n+i],p[2*n+i],p[3*n+i]};
    }
    // p begins with one packed word per coarse input cell. The first
    // byte is reconstructed from all four fine samples, including ties.
    static void build(uint32_t* p,const uint8_t* fine,size_t pitch){
        auto* low=reinterpret_cast<uint8_t*>(p+count(0));
        for(unsigned y=0;y<Width/2;y++)for(unsigned x=0;x<Width;x++){
            const size_t i=y*Width+x;
            const auto* f=fine+2*y*pitch+2*x;
            const unsigned v=sum<unsigned>(f[0],f[1],f[pitch],f[pitch+1]);
            p[i]=(p[i]&~255u)|(v>>2);
            low[i]=uint8_t(v&3);
        }
        for(int k=1;k<levels;++k){
            const int w=Width>>k;
            const size_t n=count(k);
            uint32_t* next=p+words(k-1);
            for(int y=0;y<w/2;y++)for(int x=0;x<w;x++){
                const size_t from=4*w*y+2*x,i=w*y+x;
                const auto at=[&](size_t j){return read(p,k-1,from+j);};
                const Total t=sum(at(0),at(1),at(2*w),at(2*w+1));
                if(k<=3){
                    next[i]=t.a|(t.b<<16);
                    next[n+i]=t.c|(t.d<<16);
                }else{
                    next[i]=t.a;next[n+i]=t.b;next[n*2+i]=t.c;next[n*3+i]=t.d;
                }
            }
            p=next;
        }
    }
};
}
