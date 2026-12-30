#pragma once
// The organic horizon occupies exposed mineral ground, under both the
// resolved stems and their filtered stand. Keep the parent spectrum in
// the column and describe the form of its contact here.
namespace loam {
struct Horizon {
    F live,spent,wood,mantle;
};
inline Horizon depth(const terrestrial::Column& c,const Surface& s,V up){
#ifdef PERI_PLANT_MEADOW
    auto sheet=community::meadow(c.sward,c.trees,c.dry);
    F live=sheet.live,spent=sheet.litter,wood=sheet.wood;
#else
    F total=sat(c.grass+c.trees*cover::undergrowth);
    F wood=smooth(.032f,.60f,c.trees);
    F spent=total*(.112f+.165f*wood+(.727f-.121f*wood)*smooth(.186f,.865f,c.dry-.097f*wood));
    F live=total-spent;
#endif
    // Fine roots occupy pores between adjacent shoots. Beneath trees
    // incoming litter also extends into gaps where few live herbs grow.
    V bed=s.bedGradient-up*dot(up,s.bedGradient);
    F root=sat(live+.73f*spent+.47f*c.trees);
    F mat=(1.f-sq(1.f-root))*smooth(.67f,.037f,dot(bed,bed));
    F cover=mat*(1.f-sat(c.frost+s.riverWet+s.inundation));
    return {live,spent,wood,cover};
}
}
