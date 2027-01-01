#pragma once
// All the air of one picture, computed once. Rays stand on a lattice of the
// picture, 4 x 4 of them to a block, and every ray keeps what it has gathered
// at fixed distances. A pixel reads the four rays around it at its own depth,
// whatever stands there: land, a wall, a leaf, a pane or the sky.
// A block depends on the camera and the world alone, so any thread or machine
// that needs one gets the same numbers, and nobody computes one it does not need.
namespace airbank {
constexpr int lanes=16,side=4;
// A lane without a hit may bring any distance or direction, also one that is no number. Whatever comes, a place in
// memory stays inside: it is held there as a whole number, after the last sum with fractions.
inline I inside(I i,int last){return _mm512_max_epi32(_mm512_min_epi32(i,ivec(last)),ivec(0));}
inline F inside(F row,int last){return toF(inside(toI(row),last));}
// Distances of the stored rows: the first, then each a fixed share further.
template<int count> struct Reach {
    float at[count+1],inverse,scale;
    Reach(double first,double last){
        const double ratio=std::pow(last/first,1./(count-1));
        at[0]=0;for(int i=0;i<count;i++)at[i+1]=float(first*std::pow(ratio,i));
        inverse=float(1./first);scale=float(1./std::log2(ratio));
    }
    // Row below a distance, and the share of the way to the next. What lies behind the eye has the first row.
    inline void find(F s,F& row,F& share)const{
        s=hi(s,0.f);
        const F q=s*inverse;
        const F e=_mm512_getexp_ps(hi(q,1.f).v),m=_mm512_getmant_ps(hi(q,1.f).v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero);
        const F u=(m-1.f)/(m+1.f),w=u*u;
        const F log=e+u*(2.8853900818f+w*(.9617966939f+w*(.5770780164f+w*.4121985831f)));
        row=inside(floorF(sel(q<1.f,F(0),1.f+log*scale)),count-1);
        F a=read(row),b=read(row+1.f);
        // The logarithm may miss a knot by a rounding error.
        const Mask early=s<a,late=(s>b)&(row<float(count)-1.5f);
        row=inside(row+sel(late,F(1),F(0))-sel(early,F(1),F(0)),count-1);
        a=read(row);b=read(row+1.f);
        share=sat((s-a)/(b-a));
    }
    inline F read(F i)const{
        static_assert(count<64);
        return _mm512_i32gather_ps(toI(i),at,4);
    }
};
struct Rays {
    V d;F pixel;
    Rays(const Camera& c,int step,int bx,int by){
        const float half=c.tanHalf/c.h;
        F x,y;
        for(int i=0;i<lanes;i++){
            x.v[i]=float(2*step*(bx*side+i%side)+1-c.w)*half;
            y.v[i]=float(c.h-1-2*step*(by*side+i/side))*half;
        }
        d=norm(V(c.forward)+V(c.right)*x+V(c.up)*y);
        pixel=(2.f*half)*dot(d,V(c.forward));
    }
};
// Where a ray stands in the picture, from its direction alone.
struct Spot {
    F x,y;
    Spot(const Camera& c,V d){
        const float half=c.tanHalf/c.h;
        const F k=(.5f/half)/hi(1.e-6f,dot(d,V(c.forward)));
        x=hi(lo(float(c.w-1),dot(d,V(c.right))*k+.5f*float(c.w-1)),0.f);
        y=hi(lo(float(c.h-1),.5f*float(c.h-1)-dot(d,V(c.up))*k),0.f);
    }
};
// Rows of `fields` numbers for 16 rays. Blocks lie in one piece of address
// space; only those that were needed ever take memory.
template<int step_,int fields_,int count_> struct Sheet {
    static constexpr int step=step_,fields=fields_,count=count_;
    static constexpr int stride=fields*(count+1)*lanes;           // floats to a block
    float* data=nullptr;size_t bytes=0;
    std::unique_ptr<std::atomic<unsigned>[]> state;               // stamp and number of finished rows
    std::unique_ptr<std::atomic<unsigned char>[]> door;
    int nx=0,ny=0;unsigned stamp=0;
    ~Sheet(){if(data)munmap(data,bytes);}
    void open(const Camera& c){
        const int x=(c.w-1)/(step*side)+2,y=(c.h-1)/(step*side)+2;
        if(x!=nx||y!=ny){
            if(data)munmap(data,bytes);
            nx=x;ny=y;stamp=0;bytes=size_t(x)*y*stride*sizeof(float);
            void* p=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
            if(p==MAP_FAILED)throw std::bad_alloc();
            data=static_cast<float*>(p);
            state.reset(new std::atomic<unsigned>[size_t(x)*y]{});
            door.reset(new std::atomic<unsigned char>[size_t(x)*y]{});
        }
        if(++stamp==1u<<24){for(int i=0;i<nx*ny;i++)state[i]=0;stamp=1;}
    }
    F* rows(int block)const{return reinterpret_cast<F*>(data+size_t(block)*stride);}
    // Finish the first `need` rows of a block. extend(rays, rows, from, to)
    // continues from what is there.
    template<bool lookAhead=false,class Extend> inline void want(const Camera& c,int bx,int by,int need,const Extend& extend){
        const int block=by*nx+bx;
        unsigned now=state[block].load(std::memory_order_acquire);
        if((now>>8)==stamp&&int(now&255u)>=need)return;
        grow<lookAhead>(c,bx,by,need,extend);
    }
    template<bool lookAhead,class Extend> __attribute__((noinline)) void grow(const Camera& c,int bx,int by,int need,const Extend& extend){
        const int block=by*nx+bx;
        for(int spin=0;door[block].exchange(1,std::memory_order_acquire);)if(++spin<64)_mm_pause();else{spin=0;sched_yield();}
        const unsigned now=state[block].load(std::memory_order_relaxed);
        const int have=(now>>8)==stamp?int(now&255u):0;
        if(have<need){
            // A neighbouring depth often needs one more interval. Reserve
            // it only on a real miss, after taking the lock. A request
            // already covered by that interval must reuse it as it stands.
            if constexpr(lookAhead)need=std::min(count,need+1);
            extend(Rays(c,step,bx,by),rows(block),have,need);
            state[block].store(stamp<<8|unsigned(need),std::memory_order_release);
        }
        door[block].store(0,std::memory_order_release);
    }
    // The four rays around each of 16 places.
    struct Corners {
        I at[4];F u,v;int x0,x1,y0,y1;
    };
    Corners around(const Spot& s)const{
        Corners q;
        const F x=s.x*(1.f/step),y=s.y*(1.f/step),i=floorF(x),j=floorF(y);
        q.u=x-i;q.v=y-j;
        const I a=inside(toI(i),nx*side-2),b=inside(toI(j),ny*side-2);
        auto node=[&](I x,I y){
            const I block=addi(muli(shr(y,2),nx),shr(x,2));
            const I lane=addi(_mm512_slli_epi32(_mm512_and_si512(y,ivec(3)),2),_mm512_and_si512(x,ivec(3)));
            return addi(muli(block,stride),lane);
        };
        const I a1=addi(a,ivec(1)),b1=addi(b,ivec(1));
        q.at[0]=node(a,b);q.at[1]=node(a1,b);q.at[2]=node(a,b1);q.at[3]=node(a1,b1);
        q.x0=_mm512_reduce_min_epi32(a)>>2;q.x1=_mm512_reduce_max_epi32(a1)>>2;
        q.y0=_mm512_reduce_min_epi32(b)>>2;q.y1=_mm512_reduce_max_epi32(b1)>>2;
        return q;
    }
    inline F read(I at,I row,int field,Mask lanesReady=0xffff)const{
        // Another thread may still be constructing the blocks for the other lanes.
        return _mm512_mask_i32gather_ps(_mm512_setzero_ps(),lanesReady,addi(at,addi(muli(row,fields*lanes),ivec(field*lanes))),data,4);
    }
};

// exp(-x) and ln, good to a few parts in a million.
inline F fade(F x){return daylight::transmission(x);}
inline F ln(F x){
    const F e=_mm512_getexp_ps(x.v),m=_mm512_getmant_ps(x.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero);
    const F u=(m-1.f)/(m+1.f),w=u*u;
    return e*.69314718056f+u*(2.f+w*(.66666667f+w*(.4f+w*.28571429f)));
}
// Clear air: optical depth and the light gathered so far, as it is. Between two
// rows the light follows the depth, so few rows hold both exactly.
constexpr int gasRows=40,cloudRows=40;
inline const Reach<gasRows>& gasReach(){static const Reach<gasRows> r(.0002,2.4);return r;}
inline const Reach<cloudRows>& cloudReach(){static const Reach<cloudRows> r(.00012,1.4);return r;}
using Gas=Sheet<16,6,gasRows>;
using CloseGas=Sheet<4,6,gasRows>;                    // toward the edge of the planet, seen from above
using Coarse=Sheet<8,5,cloudRows>;
using Close=Sheet<4,5,cloudRows>;
using Fine=Sheet<2,5,cloudRows>;
// A camera above the clouds sees the ground through all of the air. There a
// row is a height, from the highest air in front of the eye down to the ground.
constexpr float overview=.045f;
struct Fall {
    float top,low;int count;bool curved;
    inline float at(int i)const{const float q=1.f-float(i)/count;return low+(top-low)*(curved?q*q:q);}
    inline void find(F height,F& row,F& share)const{
        F q=sat((height-low)*(1.f/(top-low)));if(curved)q=sqrtF(q);
        const F x=float(count)*(1.f-q);
        row=inside(floorF(x),count-1);
        const F a=1.f-row*(1.f/count),b=a-1.f/count;
        share=curved?sat((sq(a)-sq(q))/(sq(a)-sq(b))):sat(x-row);
    }
};
// At the top of the cloud shell, each ray stores its integral at distances.
// At overview height it stores the integral where it crosses fixed heights.
// Move the knots themselves between those positions. No second cloud walk.
template<class Ray> struct CloudArc {
    const Ray& ray;
    F impact,enter,leave,rise;
    float top,base,phase;
    CloudArc(const Ray& r,F hit,float roof,float ground,float blend):
        ray(r),impact(hit),top(roof),base(ground),phase(blend){
        const F high=r.root(top,hit);
        enter=hi(0.f,r.enter(top,high));
        leave=hi(enter,lo(r.exit(top,high),sel((hit<sq(r.radius+base))&(r.pivot>0.f),r.enter(base,r.root(base,hit)),F(1.e3f))));
        // A ray grazing the planet may cross a height twice. Keep distance
        // knots for it until its own ray takes over at the limb.
        rise=blend*mask(smooth(.0f,.02f,sqrtF(1.f-lo(1.f,hit/sq(r.radius+base)))),r.pivot>0.f);
    }
    inline F point(F i,F d)const{
        const F h=base+(top-base)*(1.f-i*(1.f/cloudRows));
        const F down=hi(0.f,ray.enter(h,ray.root(h,impact)));
        return mix(hi(enter,lo(leave,d)),down,rise);
    }
    inline void find(F s,F& row,F& share,F& from,F& past)const{
        const auto& reach=cloudReach();
        row=F(0);
        static_assert(cloudRows>32 && cloudRows<=64);
        for(int step=32;step;step/=2){
            const F i=lo(row+float(step),float(cloudRows-1));
            row=sel(s>point(i,reach.read(i)),i,row);
        }
        const F a=point(row,reach.read(row)),b=point(row+1.f,reach.read(row+1.f));
        share=sel(b>a+1.e-7f,sat((s-a)/hi(1.e-7f,b-a)),sel(s>a,F(1),F(0)));
        // Distance rows also use the cloud's first moment to place light in
        // a long interval. Release that correction as the knots move.
        from=a;past=hi(s-a,0.f)*(1.f-phase);
    }
};
// The rays of one camera, kept while one order is drawn. Only air.hpp looks inside.
struct Bank;
Bank* find(const Camera&);
void begin();
}
