#pragma once
// Inside peri::geo after terrestrial::Column. An annual habitat is
// independent of either eye. A leaf still on the ray is removed from
// its integral according to the same fade used for the explicit shoot.
namespace regionalHerbs {
inline F mosaic(V site,float pitch,uint32_t salt){
    // Identical 24-bit lattice and interpolation order to Colony::bed.
    V t=site*pitch,corner(floorF(t.x),floorF(t.y),floorF(t.z));
    F a=ease(t.x-corner.x),b=ease(t.y-corner.y),c=ease(t.z-corner.z);
    constexpr int x=0x51633e2d,y=0x68bc21eb,z=0x02e5be93;
    I h=addi(addi(muli(toI(corner.x),x),muli(toI(corner.y),y)),
             addi(muli(toI(corner.z),z),ivec(int(salt))));
    auto pair=[&](I key){
        F left=rand(key),right=rand(addi(key,ivec(x)));
        return left+a*(right-left);
    };
    auto row=[&](I stage){F l=pair(stage);return l+b*(pair(addi(stage,ivec(y)))-l);};
    F l=row(h);
    return l+c*(row(addi(h,ivec(z)))-l);
}
inline Phase<F> recruitment(V site,F height,F footprint){
    F clone=0.f,bed=0.f;
    if(any(footprint<56.f)){
        clone=(mosaic(site,201147.f,0xaceb463du)-.5f)*smooth(56.f,13.f,footprint);
        if(any(footprint<12.f))
            bed=(mosaic(site,918277.f,0x154ad123u)-.5f)*smooth(12.f,2.4f,footprint);
    }
    return phase(site,height,clone,bed,smooth(196.f,31.f,footprint),smooth(41.f,4.f,footprint),
                 [](F x,F y,F z,float pitch,uint32_t salt,F gain){
                     if(!any(gain>0.f))return F(0.f);
                     F weight=pitch<200000.f?gain:sq(gain);
                     return weight*(mosaic({x,y,z},pitch,salt)-.5f);
                 });
}
#include "rosette-area.hpp"
inline V receive(const Frame& frame,V input,V site,V ray,V normal,F height,F caution,F meters,F footprint,
                 F grass,F trees,const ecology::Field& guilds){
    F lat=biosphere::latitude(site);
    auto mass=distribution(guilds,lat);
    F slope=sat(dot(site,normal));
    F clearing=ease(sat((height-7790.16f)*.31f))*smooth(11110.f,9800.f,height)*
               smooth(.942f,.804f,absF(lat))*(1.f-.63f*smooth(.94f,.61f,slope));
    F dry=ecology::drought(guilds);
    F density=sat(.131f+.69f*guilds.tree()+.96f*guilds.shrubs()+.513f*guilds.sedges);
    F biomass=.2438f+.5166f*density;
    F support=sat((1.347f*grass+cover::undergrowth*trees)*(.784f+.386f*sat(.36f+.81f*biomass)));
    F viable=mask(clearing*support*(1.f-.731f*dry),caution>0.f);
    F population=mass.cushion+mass.vent+mass.fan+mass.canal;
    auto upright=(viable>0.f)&(population>0.f)&(meters>17.01f);
    auto dryLand=(viable>0.f)&(dry>.0108f)&(meters>6.174f);
    auto active=upright|dryLand;
    if(!any(active))return input;
    // The projected shell accepts 11/16 of an 0.82-cell thickness.
    // Integrate squared plant size against each uniform size draw,
    // with an additional 0.759 recruitment factor in the shorter layer.
    F support1=.281f*smooth(17.01f,27.f,meters);
    F support2=.283f*smooth(39.06f,62.f,meters);
#ifdef PERI_PLANT_HABIT
    F cold=plantHabit::cold(plantHabit::annual(site,height));
    support1=support1*sq(plantHabit::stature(cold,1));
    support2=support2*sq(plantHabit::stature(cold,2));
#endif
    F load=viable*(support1+support2)*sq((.63f+.73f*biomass)*(1.f-.243f*dry));
    auto line=recruitment(site,height,footprint);
    load=load*line.colonized*caution;
// The ground pigment has no moving wind field.
    // Express the root chart's tangent-plane gradient through
    // the same two unit normals available to a distant receiver.
    F tangent2=sat(1.f-sq(slope))/hi(.001f,sq(slope));
    F lean=inclination(tangent2);
    V direction=site*(1.f-lean)+normal*(lean/hi(.0316f,slope));
    // These intercepted sections come from live, soil-admitted
    // shoots with self-occlusion resolved for three inclinations.
    // The correction term vanishes at both endpoint directions.
    V risen=norm(direction);
    F mu=hi(.219f,dot(-ray,risen));
    mu=lo(1.f,mu);
    F side=sq(1.f/mu)-1.f,skew=1.f-sq(mu);
    auto projected=[&](float nadir,float profile,float oblique){
        return sqrtF(hi(0.f,nadir*nadir+profile*profile*side+oblique*skew));
    };
    F a=mass.cushion*sq(.719f+.617f*line.flush)*projected(0.206370f,0.194565f,0.037242f);
    F b=mass.vent*sq(.672f+.363f*line.flush)*projected(0.252060f,0.302656f,0.006996f);
    F c=mass.fan*sq(.709f+.402f*line.flush)*projected(0.203682f,0.317929f,-0.033653f);
    F e=mass.canal*sq(.792f+.321f*line.flush)*projected(0.385230f,0.164921f,0.025399f);
    if(any(active&((c+e)>0.f))){
        // The mature runners turn toward a gap in the same part of
        // the sky, and away from the rising bank. The transverse
        // moment vanishes in a level view or directly overhead.
        // Coefficients from projected eight-bearing shoot surveys.
        constexpr auto star=::ephemeris::polar;
        V pole=biosphere::seasonal()?V(float(star.x),float(star.y),float(star.z)):V(0,1,0);
        V daylight=cross(pole,site)*.432f-pole*lat;
        V r=-ray;
        auto gain=[&](float drainage,float forward,float right){
            V flux=daylight-site*drainage;
            V tangent=flux-risen*dot(flux,risen);
            V ax=tangent*(1.f/sqrtF(hi(.0036f,dot(tangent,tangent))));
            return 1.f+(forward*dot(r,ax)+right*dot(r,cross(risen,ax)))*sat(dot(r,risen));
        };
        c=c*gain(2.361f,.142f,.091f);
        e=e*gain(4.371f,.107f,-.0085f);
    }
    F total=a+b+c+e;
    F optical=load*total;
    // Mean squared pigment of the intercepted tissue. A chamber's
    // projected area counts once regardless of the two optical shells.
    V moment=V(0.249578f,0.231503f,0.136002f)*a+V(0.125768f,0.239209f,0.104057f)*b+V(0.281691f,0.215488f,0.082731f)*c+V(0.081241f,0.247696f,0.113848f)*e;
    V linear=input*input;
    V donor=moment*(1.f/hi(.000001f,total));
#ifdef PERI_PLANT_COMMUNITY
    auto siteDye=community::field(site,height,guilds,guilds.tree(),0.f,footprint);
    V spectra=siteDye.herb(terrestrial::rootPower(donor));donor=spectra*spectra;
#endif
    if(any(dryLand)){
        V axis=norm(site*.187f+normal*(.813f/hi(.0316f,slope)));
        F incidence=lo(1.f,hi(.219f,dot(-ray,axis)));
        auto leaves=exposedLeaves(dry,height,site,lat,guilds,biomass,
                        viable*caution,population*line.colonized,incidence,meters);
        F weight=optical+leaves.mass;
        donor=sel(dryLand,donor+(leaves.power-donor)*(leaves.mass/hi(.0000001f,weight)),donor);
        optical=sel(dryLand,weight,optical);
    }
    if(landsheet::on()){const V slept=community::sleeping(terrestrial::rootPower(donor),landplants::asleep(site,F(0.f)));donor=slept*slept;}
    F occupancy=terrestrial::unionArea(optical);
    V bed=linear+(donor-linear)*occupancy;
    return sel(active,terrestrial::rootPower(bed),input);
}
}
