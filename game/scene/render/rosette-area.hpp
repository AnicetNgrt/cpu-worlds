// Within regionalHerbs. Only the dry woodland and exposed upland cohorts
// intercepted by a rosette contribute here. Roots admitted to the taller
// lineages have already spent the same chamber budget.
struct RosetteFlux {
    F mass;
    V power;
};
inline RosetteFlux exposedLeaves(F dryness,F height,V site,F latitude,
                                  const ecology::Field& guilds,F biomass,F wettable,
                                  F canopy,F incidence,F meters){
    auto colour=heath::colony(guilds,latitude);
    // Mean drought after the near-field soil storage test. The dry
    // spell can promote an armour leaf but cannot create a new root.
    F dry=.829f*dryness;
    F gate=wettable*dry*smooth(.009f,.047f,dry);
    F red=smooth(.11f,.37954f,colour.red),wax=smooth(.106f,.42447f,colour.wax);
    F abundance=smooth(.292f,.77047f,biomass);
    F water=sat(.54f*abundance+.29f*wax-1.11f*dry+.14f);
    F need=hi(sat(dry+.78f*red),hi(water,abundance*.69f));
    // Both recruitments use the same quantile, so either may block
    // the armoured form. Integrate over the short-scale moisture draw.
    F first=sat(1.f-hi(.68f*.529f*need,.759f*canopy));
    F second=sat(1.f-hi(.529f*need,canopy));
    F span=sq((.63f+.73f*biomass)*(1.f-.243f*dry));
    // Exact squared size moments times seed density and entry roll.
    // 14/16 short seeds or 11/16 longer ones in a 0.82 cell shell.
    // The odds of a dry rosette are .161 or .719 times .584, after
    // multiplication by soil stress and any competing recruitment.
    F low=.28639215f*smooth(6.174f,9.8f,meters);
    F middle=.15547080f*first*smooth(11.34f,18.f,meters);
    F high=.11906739f*second*smooth(21.42f,34.f,meters);
#ifdef PERI_PLANT_HABIT
    F cold=plantHabit::cold(plantHabit::annual(site,height));
    low=low*sq(plantHabit::stature(cold,0));
    middle=middle*sq(plantHabit::stature(cold,1));
    high=high*sq(plantHabit::stature(cold,2));
#endif
    // Measured silhouettes include overhanging guard leaves, closed
    // reservoirs and flowers with the same ground clipping as the rig.
    F mix2=sq(incidence),rim=sq(1.f/incidence)-1.f;
    // Guard leaf, chamber and collar overlap after growing on a slope.
    F leaf0=sqrtF(0.04032315f+0.01295565f*rim+0.01215318f*(1.f-mix2));
    F leaf1=sqrtF(0.06237956f+0.02232357f*rim+0.02007228f*(1.f-mix2));
    F leaf2=sqrtF(0.06151474f+0.02245158f*rim+0.02001543f*(1.f-mix2));
    F mass=gate*span*(low*leaf0+middle*leaf1+high*leaf2);
    // Squared pigment of the first surface, including desiccation,
    // wax and anthocyanin. The shell on the far side is not visible.
    V power=V(.089f,.144f,.044f)+V(.043f,-.047f,-.012f)*dry+
            V(.071f,-.066f,-.014f)*colour.red+V(.002f,-.009f,.021f)*colour.wax;
    return {mass,power};
}
