// Inside peri::geo, before seed-dispersal.hpp. Birch groves of Pelagos.
// A grove is a rule of the place: the shared climate score for birch and two
// waves of seed rain fixed to the planet. The rooted tree and the far canopy
// ask the same function. Line 7 of the ecotype tables is its leaf.
namespace birch {
inline bool on(){
    static const bool v=[]{const char* s="1";return s&&*s=='1';}();
    return v;
}
// Habit of the crown among the eight of scaffold.hpp: 7 hangs its twigs.
inline int form(){
    static const int v=[]{const char* s="7";return s&&*s>='0'&&*s<='7'?*s-'0':7;}();
    return v;
}
inline bool reeds(){
    static const bool v=[]{const char* s="1";return s&&*s=='1';}();
    return v;
}
constexpr unsigned line=7;
constexpr double wide=1370.,narrow=390.;
constexpr uint32_t saltWide=0x4b1ec7a3u,saltNarrow=0x9d02f75bu;
inline bool is(unsigned family){return (family&(crownPopulation::ecotype|7u))==(crownPopulation::ecotype|line);}
// Share of birch among the trees that stand here.
inline float grove(float climate,float a,float b,float fewer=0.f){
    float reach=crownPopulation::ease1((climate-.10f)*(1.f/.30f));
    return .92f*reach*crownPopulation::ease1((.80f*a+.52f*b+.80f*climate-.34f-fewer)*(1.f/.42f)+.5f);
}
inline F grove(F climate,F a,F b,F spread,F fewer=F(0.f)){
    F reach=smooth(.10f,.40f,climate),half=.21f+.9f*spread;
    return .92f*reach*ease(sat((.80f*a+.52f*b+.80f*climate-.34f-fewer)/(half*2.f)+.5f));
}
inline float share(const double* dir,double radius,double elevation){
    const float climate=float(biome::suitability(dir[0],dir[1],dir[2],elevation-7790.).birch);
    if(climate<=.10f)return 0.f;
    return grove(climate,crownPopulation::seedRain(dir,radius,wide,saltWide),
                 crownPopulation::seedRain(dir,radius,narrow,saltNarrow),.50f*newland::within(dir));
}
// Umbrella crowns belong to warm land. Where the year is cold their seeds come up
// as pines, on dry ground mostly, or as birch on deeper and wetter soil.
inline float cold(const double* dir,double elevation){
    const float mean=float(biome::suitability(dir[0],dir[1],dir[2],elevation-7790.).annualC);
    return crownPopulation::ease1((13.5f-mean)*(1.f/6.f));
}
inline void boreal(crownPopulation::Mixture& m,V n,F h){
    F c=smooth(13.5f,7.5f,biome::suitability(n,h-7790.f).annualC);
    m.cohort[0]=m.cohort[0]+c*m.cohort[2];m.cohort[4]=m.cohort[4]+c*m.cohort[6];
    m.cohort[2]=m.cohort[2]*(1.f-c);m.cohort[6]=m.cohort[6]*(1.f-c);
}
// The grove around the eye, for the plants on its floor. It changes over hundreds of metres.
inline float here(const double* eye){
    static thread_local double at[3]{1e300,0,0};
    static thread_local float value=0.f;
    if(at[0]!=eye[0]||at[1]!=eye[1]||at[2]!=eye[2]){
        for(int k=0;k<3;k++)at[k]=eye[k];
        const double R=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        const double dir[3]={eye[0]/R,eye[1]/R,eye[2]/R};
        value=share(dir,planets[0][0]*1.e6,R-planets[0][0]*1.e6);
    }
    return value;
}
// White skin with black marks: thin dashes across the stem in uneven groups,
// torn scars and eyes where limbs fell, and a cracked dark foot below one
// metre. Small places peel. The far stem is the mean of these.
inline constexpr Vec skin{.858f,.838f,.782f};
inline constexpr Vec mean{.755f,.733f,.677f};
inline V bark(V radial,V up,F height,F width,float seed,float girth){
    const F close=smooth(.034f,.006f,width),far=smooth(.21f,.045f,width);
    const F tone=noise(radial*3.1f+up*(height*1.9f+seed*7.3f));
    V paint=V(skin)*(.955f+.07f*tone);
    paint=mix(paint,V(.81f,.655f,.52f),.30f*smooth(.25f,.8f,noise(radial*5.3f+up*(height*6.7f-seed*3.1f))));
    F dark=0.f,grit=0.f;
    if(any(width<.034f)){
        const F group=noise(radial*2.3f+up*(height*3.7f-seed*4.1f));
        grit=close*noise(radial*23.f+up*(height*47.f+seed*2.3f));
        // Peeled places: at most a hand wide, torn along the horizontal.
        // Only a thin edge curls up, with its shadow inside.
        const F strip=noise(radial*11.7f+up*(height*29.f+seed*5.3f))+.42f*grit-.52f+.20f*group;
        paint=mix(paint,V(.640f,.455f,.345f),(.58f*close)*smooth(0.f,.09f,strip));
        const F lip=smooth(.007f,.0016f,width);
        paint=paint*(1.f+lip*(.12f*bell((strip+.03f)*34.f)-.30f*bell((strip-.07f)*30.f)));
        // Dashes. The slow terms bend them and make their groups and lengths differ.
        const F dash=noise(radial*9.3f+up*(height*61.f+2.6f*tone+seed*13.7f));
        dark=(.70f*close)*smooth(.41f,.58f,dash+.17f*group+.10f*grit);
    }
    dark=mix(F(.09f),dark,close);
    // Scars, wider than high. Close by their outline is torn, pale threads of
    // skin cross them, and the largest open into an eye.
    const F scar=noise(radial*5.1f+up*(height*14.3f+seed*5.9f))+.24f*grit;
    const F whole=smooth(.50f,.64f,scar),thread=smooth(.20f,.62f,grit),eye=smooth(.76f,.86f,scar);
    dark=mix(dark,F(1.f),(.90f*far)*whole*(1.f-.55f*thread)*(1.f-.48f*eye*close));
    // The foot cracks into dark plates. Skin climbs down between them.
    if(any(height<1.1f)){
        const F foot=smooth(.90f,.12f,height+.17f*tone);
        const F crack=noise(radial*14.f+up*(height*3.3f+seed*2.f))+.25f*grit;
        dark=mix(dark,F(1.f),foot*smooth(-.30f,.30f,crack+1.1f*foot-.25f));
    }
    return mix(paint,V(.150f,.132f,.121f),sat(dark));
}
}
