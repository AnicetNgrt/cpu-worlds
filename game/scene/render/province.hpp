#pragma once
// Ground albedo and illumination from orogenesis, continental runoff
// and actively resolved valley walls. The annotations of each water
// sample are produced by the same surface solve as the displacement.
namespace province {
struct Basin {
    F runoff,humidity,silt,stress;
    Basin between(const Basin& b,F f)const{
        return {mix(runoff,b.runoff,f),mix(humidity,b.humidity,f),mix(silt,b.silt,f),mix(stress,b.stress,f)};
    }
};
inline Basin sample(V n){
    F d=1/hi(1.e-6f,absF(n.x)+absF(n.y)+absF(n.z)),s=hi(0,-n.y);
    F u=(n.x+sel(n.x<0,-s,s))*d,v=(n.z+sel(n.z<0,-s,s))*d;
    F x=(1+u)*(.5f*lithosphere::S)+.5f,y=(1+v)*(.5f*lithosphere::S)+.5f;
    F i=floorF(x),j=floorF(y);
    I k=toI(i+lithosphere::row*j);
    const auto* water=lithosphere::atlas().water;
    auto read=[&](int a){
#ifdef __AVX512F__
        I q=_mm512_i32gather_epi32(k,water+a,4);
#else
        I q=_mm512_i32gather_epi32(reinterpret_cast<const int*>(water)+a,k,4);
#endif
        constexpr float inv=1.f/255.f;
        return Basin{toF(shr(muli(q,16777216),24))*inv,toF(shr(muli(q,65536),24))*inv,
                     toF(shr(muli(q,256),24))*inv,toF(shr(q,24))*inv};
    };
    F r=x-i;
    constexpr int row=lithosphere::row;
    return read(0).between(read(1),r).between(read(row).between(read(row+1),r),y-j);
}
// The new crust stores its runoff graph beside elevation. Interpolate
// discharge and precipitation over the same folded cells, including the
// pole and face transitions. Its drainage is independent of the legacy
// template that still supplies undeployed worlds.
struct Groundwater { F flux,rain,relief,elevation; };
inline Groundwater district7302(V p){
    const auto& chart=plates::pelagos();
    if(!chart.channels){
        auto old=sample(p);
        return {old.runoff*135.f,old.humidity,old.stress,189.f+1573.f*old.stress};
    }
    int N=chart.header->n,W=N+2;
    F inv=1.f/hi(.001f,absF(p.x)+absF(p.y)+absF(p.z));
    F fold=hi(0.f,-p.y);
    F u=(1.f+(p.x+sel(p.x<0.f,-fold,fold))*inv)*(.5f*N)+.5f;
    F v=(1.f+(p.z+sel(p.z<0.f,-fold,fold))*inv)*(.5f*N)+.5f;
    F a=lo(float(N),hi(0.f,floorF(u))),b=lo(float(N),hi(0.f,floorF(v)));
    F x=sat(u-a),y=sat(v-b);
    I k=addi(toI(a),muli(toI(b),W));
    auto layer=[&](I q,I r,I s,I t,int shift,int bits){
        auto get=[&](I m){return toF(shr(m,shift)&ivec((1<<bits)-1));};
        return mix(mix(get(q),get(r),x),mix(get(s),get(t),x),y);
    };
    const auto* water=chart.channels;
    const auto* relief=chart.bed;
    I q=ecology::word(water,k),r=ecology::word(water+1,k);
    I s=ecology::word(water+W,k),t=ecology::word(water+W+1,k);
    F discharge=layer(q,r,s,t,19,8);
    F rain=layer(q,r,s,t,27,5);
    F folded=layer(ecology::word(relief,k),ecology::word(relief+1,k),
                   ecology::word(relief+W,k),ecology::word(relief+W+1,k),24,7);
    // The low fifteen bits store elevation above mean water in
    // thirds of a metre. This is the datum used by the PVE succession
    // solve, independent of observer height and rendering footprint.
    F elevation=layer(q,r,s,t,0,15)*(1.f/3);
    return {discharge,rain*(1.f/31),folded*(1.f/80),elevation};
}
} // namespace province
