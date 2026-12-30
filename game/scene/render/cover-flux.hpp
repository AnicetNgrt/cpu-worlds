#pragma once
// Included inside peri::cover after the single-pair transfer.
#if defined(__AVX512F__)
// The four flux pairs are disjoint. Solve one channel block for every
// pair in parallel while preserving the original per-channel sums.
namespace flux4 {
using Quad=float __attribute__((vector_size(64)));
inline Quad row(Block a,Block b,Block c,Block d){
    Quad v;
    __builtin_memcpy(reinterpret_cast<char*>(&v),&a,16);
    __builtin_memcpy(reinterpret_cast<char*>(&v)+16,&b,16);
    __builtin_memcpy(reinterpret_cast<char*>(&v)+32,&c,16);
    __builtin_memcpy(reinterpret_cast<char*>(&v)+48,&d,16);
    return v;
}
template<int k> inline Block part(Quad v){
    return __builtin_shufflevector(v,v,k*4,k*4+1,k*4+2,k*4+3);
}
template<int k> inline Quad channel(Quad v){
    return __builtin_shufflevector(v,v,k,k,k,k,k+4,k+4,k+4,k+4,k+8,k+8,k+8,k+8,k+12,k+12,k+12,k+12);
}
inline Quad all(float a){return Quad{}+a;}
inline Quad low(Quad a,Quad b){return a<b?a:b;}
inline Quad high(Quad a,Quad b){return a>b?a:b;}
inline Quad sum(Quad p){
    return (channel<0>(p)+channel<1>(p))+(channel<2>(p)+channel<3>(p));
}
inline Quad magnitude(Quad q){return q<0.f?-q:q;}
inline Quad move(Quad p,Quad q,Quad slope){
    Quad available=low(p,q);
    Quad bare=high(all(0.f),255.f-high(sum(p),sum(q)));
    Quad center=sum(available*slope)/high(all(.00001f),sum(available)+bare);
    Quad difference=slope-center;
    Quad residual=available>0.f?magnitude(difference):0.f;
    Quad norm=high(high(all(.327f),magnitude(center)),
                   high(high(channel<0>(residual),channel<1>(residual)),
                        high(channel<2>(residual),channel<3>(residual))));
    return available*difference*(.985f/norm);
}
inline Quad pigment(const Palette& paint,Quad delta){
    auto apply=[&](Block c,Quad amount){return row(c,c,c,c)*amount;};
    return apply(paint.pigment[0],channel<0>(delta))+apply(paint.pigment[1],channel<1>(delta))
          +apply(paint.pigment[2],channel<2>(delta))+apply(paint.pigment[3],channel<3>(delta));
}
template<Block Spectrum::*field,int a,int b,int c,int d> inline Quad load(Spectrum* s){
    return row(s[a].*field,s[b].*field,s[c].*field,s[d].*field);
}
template<Block Spectrum::*field,int a,int b,int c,int d> inline void store(Spectrum* s,Quad v){
    s[a].*field=part<0>(v);s[b].*field=part<1>(v);s[c].*field=part<2>(v);s[d].*field=part<3>(v);
}
inline void balance(Spectrum* s,const Palette& paint,Block y,Block x,Block l,Block r){
    Quad p=load<&Spectrum::area,7,11,6,8>(s);
    Quad q=load<&Spectrum::area,17,13,18,16>(s);
    Quad delta=move(p,q,row(y,x,l,r));
    Quad earth=load<&Spectrum::power,7,11,6,8>(s),soil=load<&Spectrum::power,17,13,18,16>(s);
    Quad a=load<&Spectrum::crown,7,11,6,8>(s),b=load<&Spectrum::crown,17,13,18,16>(s);
    Quad flux=pigment(paint,delta);
    store<&Spectrum::area,7,11,6,8>(s,p+delta);
    store<&Spectrum::area,17,13,18,16>(s,q-delta);
    Quad pa=channel<3>(a),pb=channel<3>(b);
    if(_mm512_cmp_ps_mask(pa+pb,all(0.f),_CMP_NEQ_UQ)){
        Quad timber=channel<tree-1>(delta);
        auto reverse=timber<0.f;
        Quad donor=reverse?a:b,receive=reverse?pb:pa;
        Quad moved=magnitude(timber)/high(all(.000001f),channel<tree-1>(reverse?p:q));
        Quad visible=moved*(1.f-receive*(1.f-moved)),gap=1.f-receive;
        Quad part=low(visible,gap/high(all(.000001f),channel<3>(donor)));
        Quad wood=donor*(reverse?-part:part);
        flux=flux*(1.f-.5f*(pa+pb))-(reverse?soil:earth)*(channel<3>(wood)/high(all(.000001f),gap));
        a+=wood;b-=wood;
        store<&Spectrum::crown,7,11,6,8>(s,a);
        store<&Spectrum::crown,17,13,18,16>(s,b);
        pa=channel<3>(a);pb=channel<3>(b);
    }
    flux=low(low((1.f-pa)-earth,soil),high(high(-earth,soil-(1.f-pb)),flux));
    store<&Spectrum::power,7,11,6,8>(s,earth+flux);
    store<&Spectrum::power,17,13,18,16>(s,soil-flux);
}
}
#endif
