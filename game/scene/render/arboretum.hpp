// Stem proportions are shared with collision. The terminal growth
// habit and pigment depend on seed supply, pioneer pressure and burial.
// A second family in each group gives young and mature stands distinct
// architectures without erasing fine variation within the population.
struct Arboretum {
    static int choose(const succession::Site& site,float type,float age,
                      double height,uint32_t seed,float exposure=0.f){
        auto roll=[&](uint32_t key){return float(mixBits(seed^key)>>8)*(1.f/16777216.f);};
        float pine=float(site.pine)*(1.f/255.f);
        float broad=float(site.broad)*(1.f/255.f);
        float pioneer=float(site.pioneer)*(1.f/255.f);
        float alluvial=float(site.soil);
        float frost=smooth1(float(height-8570.)/864.f);
        auto p=crownPopulation::forms(pine,broad,pioneer,alluvial,float(site.dry),float(site.mature),frost,age);
        crownPopulation::architecture(p,exposure);
        if(type<.266f)return roll(731241u)<p.pine?4:0;
        if(type>.81f)return roll(83771u)<p.fan?6:2;
        if(roll(2308534u)<p.rare)return roll(925151u)<p.pendant?7:3;
        return roll(137023u)<p.broad?5:1;
    }
    // Terminal leader and its own shoot sit above the solid trunk.
    // The narrow fir and tall column retain an upward flush. Fans
    // and pendants hold a much shorter apical brush.
    static float apex(int form){
        constexpr float a[8]={.091f,.062f,.032f,.063f,.081f,.055f,.017f,.002f};
        return a[form];
    }
    static float tuft(int form){
        constexpr float r[8]={.219f,.387f,.358f,.242f,.216f,.258f,.392f,.287f};
        return r[form];
    }
    static float plumb(int form){
        constexpr float h[8]={.351f,.347f,.196f,.327f,.397f,.288f,.161f,.467f};
        return h[form];
    }
    static Vec pigment(int form,float tint){
        // Relative absorption of blue and red by broad or needle leaves.
        // Old sunlit shoots tend towards waxy grey; fresh tissue transmits
        // more blue-green. Copper flashes occur in the pioneer population.
        return crownPopulation::pigment(form,tint);
    }
    static Vec tint(Vec c,Vec m){return Vec{c.x*m.x,c.y*m.y,c.z*m.z};}
};
