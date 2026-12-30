// Four spreading, load-bearing roots. The fork at each elbow enters
// a neighbouring patch of soil. The bank under the elbow and both tips
// is solved in world coordinates, independently of camera and weather.
// Offsets are relative to the same double precision root as the trunk.
struct Collar {
    static constexpr int arms=4,sites=4*arms;
    Vec ground[sites],shoulder[arms];
    float weight[arms];
    void grow(const double* at,Vec up,Vec bend,float girth,uint32_t code){
        static_assert(sites%nursery::lanes==0);
        Vec across=cross3(up,bend);
        Dice dice{mixBits(code^0x56ca7c45u)};
        for(int i=0;i<arms;++i){
            float a=1.570796327f*i+.642f*(dice()-.5f);
            Vec radial=step(scale(bend,std::cos(a)),across,std::sin(a));
            Vec side=cross3(up,radial);
            float extension=girth*(3.74f+2.42f*dice());
            float deflect=girth*(dice()-.5f);
            float split=(dice()>.5f?1.f:-1.f)*girth*(.65f+.81f*dice());
            weight[i]=girth*(.88f+.26f*dice());
            shoulder[i]=step(scale(up,girth*(1.46f+.79f*dice())),radial,.411f*girth);
            Vec* p=ground+4*i;
            p[0]=step(scale(radial,1.203f*girth),side,.271f*deflect);
            p[1]=step(scale(radial,.583f*extension),side,.96f*deflect);
            p[2]=step(scale(radial,extension),side,.753f*deflect-.327f*split);
            p[3]=step(scale(radial,.832f*extension),side,.96f*deflect+split);
        }
        // Use the terrain's existing four- or eight-column solver. At a
        // water margin the contact follows the bed beneath the surface.
        for(int i=0;i<sites;i+=nursery::lanes){
            nursery::D x,y,z;
            for(int j=0;j<nursery::lanes;j++){
                Vec p=ground[i+j];
                x[j]=(at[0]+p.x)*1.e-6;
                y[j]=(at[1]+p.y)*1.e-6;
                z[j]=(at[2]+p.z)*1.e-6;
            }
            nursery::Roots samples;
            samples.solve(x,y,z);
            for(int j=0;j<nursery::lanes;j++){
                Frame site;
                site.init<true>(0,x[j],y[j],z[j],&samples,j);
                // The lower edge of the buttress sits in the ground.
                // Two narrower roots taper from there into the soil.
                constexpr float exposure[4]={.244f,.037f,-.328f,-.264f};
                float level=std::min(0.f,site.bedOffset)-site.clearance;
                int k=i+j;
                ground[k]=step(ground[k],up,level+weight[k/4]*exposure[k%4]);
            }
        }
    }
};
void buttress(Vec base,float fade,float stem,const Collar& support){
    for(int i=0;i<Collar::arms;i++){
        const Vec* p=support.ground+4*i;
        float r=support.weight[i];
        Vec elbow=add(base,p[0]),joint=add(base,p[1]);
        wood(add(base,support.shoulder[i]),elbow,.614f*r,fade,stem);
        wood(elbow,joint,.429f*r,fade,stem);
        wood(joint,add(base,p[2]),.248f*r,fade,stem);
        wood(joint,add(base,p[3]),.162f*r,fade,stem);
    }
}
