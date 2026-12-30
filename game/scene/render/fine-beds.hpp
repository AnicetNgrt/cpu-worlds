#pragma once
// Beds along a height, exact close to the eye. landcover9::strata adds a number near a million metres to the height in single precision: steps of 6 to 12 cm, seen from an arm's length as a weave and as wires. Here the large part stays in double precision.
namespace finebeds {
struct Level {F at;double base;};
inline Level operator+(Level z,F more){return {z.at+more,z.base};}
inline Level strata(const Frame& f,V p,F height){
    static constexpr double A[3]={.071,.049,-.043};
    return {height+p.x*float(A[0])+p.y*float(A[1])+p.z*float(A[2]),f.crust.xyz[0]*A[0]+f.crust.xyz[1]*A[1]+f.crust.xyz[2]*A[2]};
}
inline F turns(Level z,double metres){const double b=z.base/metres;return z.at*float(1./metres)+F(float(b-std::floor(b)));}      // place in units of metres, whole numbers left out
inline F beds(Level z,double metres,int salt,F extent){
    const F seen=smooth(float(metres)*.7f,float(metres)*.15f,extent);if(!any(seen>0.f))return F(0.f);
    const F q=turns(z,metres),i=floorF(q),t=q-i;const I n=addi(toI(i),ivec(int(int64_t(std::floor(z.base/metres))&0xfffffff)));
    auto one=[&](int k){I h=addi(muli(addi(n,ivec(k)),0x1f123bb5),ivec(salt*0x3d4d51cb));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));return toF(shr(muli(h,0x2545f491),12))*(2.f/1048575.f)-1.f;};
    return mix(one(0),one(1),ease(sat((t-.5f)*4.f+.5f)))*seen;
}
// The same height cut into beds with sharp borders. own: number of the bed, -1..1 (hard to soft); rim: towards its upper border, how far it stands out over the bed above; under: towards its lower border, how far it overhangs the one below; id: whole number of the bed.
struct Shelf {F own=F(0.f),rim=F(0.f),under=F(0.f);I id=ivec(0);};
inline Shelf shelf(Level z,double metres,int salt,F extent){
    Shelf o;const F seen=smooth(float(metres)*.7f,float(metres)*.15f,extent);if(!any(seen>0.f))return o;
    const F q=turns(z,metres),i=floorF(q),t=q-i;const I n=addi(toI(i),ivec(int(int64_t(std::floor(z.base/metres))&0xfffffff)));o.id=n;
    auto one=[&](int k){I h=addi(muli(addi(n,ivec(k)),0x1f123bb5),ivec(salt*0x3d4d51cb));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));return toF(shr(muli(h,0x2545f491),12))*(2.f/1048575.f)-1.f;};
    const F me=one(0),wide=.07f+extent*float(1.6/metres),share=.07f/wide;
    o.own=me*seen;o.rim=sat((me-one(1))*.8f)*sat(1.f-(1.f-t)/wide)*share*seen;o.under=sat((me-one(-1))*.8f)*sat(1.f-t/wide)*share*seen;return o;
}
// A number -1..1 for one block: bed and joint cell together.
inline F lot(I bed,F cell,int salt){I h=addi(muli(bed,0x1f123bb5),addi(muli(toI(floorF(cell*4096.f)),0x5a3b9c71),ivec(salt*0x3d4d51cb)));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=addi(h,shr(h,13));return toF(shr(muli(h,0x2545f491),12))*(2.f/1048575.f)-1.f;}
}
