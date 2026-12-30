// Part of Aurelia. Preintegrate the slowly varying weather terms along
// opposite sides of a packet in parallel. Each vector holds sixteen
// distances. The ray marcher interpolates these with in-register lookups.
// Condensation and light still use separate 3D samples on every eye ray.
#if PERI_RAYMAP && defined(__AVX512F__)
    struct Columns {
        Column a,b;
        F start,scale;
        inline void initialize(const Aurelia& air,V d,F begin,V n){
            const F idx=_mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
            auto first=[](F a){return F(_mm512_permutexvar_ps(_mm512_setzero_si512(),a.v));};
            auto last=[](F a){return F(_mm512_permutexvar_ps(_mm512_set1_epi32(15),a.v));};
            F tangent=sqrtF(hi(.0081f,1-sq(dot(n,d))));
            F spacing=(PERI_RAYMAP*.001f)/hi(first(tangent),last(tangent));
            start=begin;
            scale=1/spacing;
            F left=first(begin)+spacing*idx,right=last(begin)+spacing*idx;
            V l(first(d.x),first(d.y),first(d.z));
            V r(last(d.x),last(d.y),last(d.z));
            a=air.column(norm(air.o+l*left));
            b=air.column(norm(air.o+r*right));
        }
        inline Column sample(F t)const{
            F x=lo(14.999999f,hi(0,(t-start)*scale));
            I j=toI(x),k=addi(j,ivec(1));
            const F fraction=x-toF(j);
            const F q=F(_mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15))*(1.f/15);
            auto interpolate=[&](F a){
                return mix(F(_mm512_permutexvar_ps(j,a.v)),F(_mm512_permutexvar_ps(k,a.v)),fraction);
            };
            auto field=[&](F x,F y){return mix(interpolate(x),interpolate(y),q);};
            V tone(field(a.tone.x,b.tone.x),field(a.tone.y,b.tone.y),field(a.tone.z,b.tone.z));
            V flow(field(a.flow.x,b.flow.x),field(a.flow.y,b.flow.y),field(a.flow.z,b.flow.z));
            return {tone,flow,field(a.ceiling,b.ceiling),0,field(a.dark,b.dark),0,field(a.heat,b.heat)};
        }
    };
#endif
