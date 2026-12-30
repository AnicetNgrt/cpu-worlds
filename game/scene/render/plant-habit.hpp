#pragma once
#define PERI_PLANT_HABIT 1
// Long-term exposure selects the architecture of an already accepted
// root. Annual forcing belongs to the physical receiver, not the eye
// or the coarser archived province elevation. Height includes 7790 m.
namespace plantHabit {
#ifdef PERI_PLANT_COMMUNITY
using Palette=community::Site<float>;
#else
struct Palette {
    Vec herb(Vec p)const{return p;}
};
#endif
inline F annual(V n,F h){
    F rain=province::district7302(n).rain;
    return ecology::temperature(biosphere::latitude(n),hi(0.f,h-7790.f))+2.7f*(rain-.5f);
}
inline F cold(F meanC){return smooth(8.7f,-2.1f,meanC);}
inline float cold(Vec n,double h){return cold(annual(V(n),F(float(h)))).v[0];}
// Only a living plant's maximum envelope changes. Settlement, bed
// address, branch topology and geometry are invariant over the year.
template<class T> inline T stature(T cold,int layer){
    float reduction=layer==0?.348f:layer==1?.581f:layer==2?.643f:
                    layer==3?.263f:layer==4?.422f:.492f;
    return 1.f-reduction*cold;
}
} // namespace plantHabit
