#pragma once
// Included inside peri::geo after landcover.hpp and before the forest floor. The wild coast of cold seas: what grows on it, what the
// spray keeps bare, and the bands at the waterline. Where rock stands and where soil lies is the common rule of landcover.hpp;
// this gives the plants of wind and salt their tones and the foot of the land its order. Nothing here knows a place.
namespace rockCoast {
inline thread_local F share;      // for the meadow: how much of this ground is such a coast, and the tone of its plants
inline thread_local V tone;
inline F ramp(F a,F b,F t){return ease(sat((t-a)/(b-a)));}      // smooth() with limits of its own for every ray
inline V dress(terrestrial::Column& c,V exposed,const Frame& f,const Surface& s,V n,F h,V p,F width,const Spot& o){
    share=F(0.f);tone=V(0.f);const auto on=o.crag>0.f;if(!any(on))return exposed;
    const auto before=c;const F up=h-7790.f,S=len(s.bedGradient-n*dot(n,s.bedGradient)),rib=sat(s.islet-1.f);const V solid=p+n*(s.raw-f.low);
    auto z_=[&](double m,int salt){return landcover::field(f,solid,m,salt,width);};
    const F n310=z_(310.,221),n67=z_(67.,222),n19=z_(19.,223),n7=z_(7.3,224),n2=z_(2.6,225),n1=z_(.83,226),n02=z_(.24,227),seen=smooth(60.f,8.f,width);
    // The stone of a volcano in the sea is dark; only its weathering makes one face lighter than the next.
    auto lum=[](V q){return .30f*q.x+.59f*q.y+.11f*q.z;};
    c.bedrock=mix(c.bedrock,V(.262f,.247f,.226f)*hi(F(.84f),lo(F(1.18f),lum(c.bedrock)*(1.f/.36f))),.88f);
    c.bedrock=isles::beds(c.bedrock,f.crust.xyz,p+V(f.up)*f.clearance,up,width,smooth(.50f,1.05f,S));
    // The ground decides where a tone lies; noise only frays its edge, in every size a pixel can show.
    const V grade=s.bedGradient-n*dot(n,s.bedGradient),pole=(V(0.f,1.f,0.f)-n*n.y)*sel(n.y>0.f,F(1.f),F(-1.f));
    const F shade=sat(.5f-.5f*dot(grade,pole)/hi(.02f,len(grade)*len(pole)))*smooth(.08f,.40f,S);      // 1 on slopes that look to the pole, away from the sun
    const F fray=.30f*n19+.28f*n7+.26f*n2+.22f*n1+.16f*n02;
    c.soil=mix(c.soil,V(.232f,.196f,.152f)*(1.f+.10f*n2+.12f*n1+.12f*n02),.70f);
    // A steep face holds no soil. Its edge is broken by ledges and cracks of every size, down to what a pixel shows.
    const F face=smooth(.52f,1.02f,S+.16f*n19+.19f*n7+.17f*n2+.13f*n1+.07f*n02);
    c.grass=c.grass*(1.f-.94f*face);c.sward=c.sward*(1.f-.94f*face);c.trees=c.trees*(1.f-face);c.crowns=c.crowns*(1.f-face);c.rock=c.rock+.90f*face*hi(0.f,1.f-c.rock-c.frost-c.grass-c.trees);
    // Bare earth: wind takes the turf from the crests, creep tears it on steep slopes, and animals tread paths along the slope.
    const F path=up*(1.f/9.f)+.85f*n67+.50f*n19+.12f*n7,off=absF(path-floorF(path)-.5f)*9.f/hi(.15f,S),tread=smooth(.22f,.42f,S)*smooth(.95f,.70f,S)*smooth(-.05f,.45f,n67+.5f*n310);
    const F track=tread*mix(smooth(.65f,.20f,off+.25f*n1),F(.05f)*S,smooth(.25f,.9f,width));
    const F worn=hi(track,.85f*smooth(.62f,1.05f,.80f*rib*(.55f+.45f*o.storm)+.62f*S+.55f*fray));
    c.grass=c.grass*(1.f-worn);c.sward=c.sward*(1.f-worn);
    // Water gathers in the hollows, wind dries the ribs.
    const F wet=sat(.66f-.85f*rib-.38f*S+.16f*shade+.08f*n310+.08f*n67+.10f*n19),wind=sat(o.storm+.08f*n310+.25f*rib);
    const V olive(.352f,.366f,.232f),straw(.470f,.440f,.300f),heather(.345f,.264f,.224f),lichen(.500f,.495f,.442f),moss(.268f,.302f,.190f);
    V t=mix(straw,olive,smooth(.02f,.52f,wet+.18f*n19+.16f*n7+.12f*n2+.10f*n1));
    t=mix(t,heather,.74f*landcover::density(sat(.08f+.40f*smooth(25.f,170.f,up)+.34f*rib-.36f*wet),.16f*n67+.30f*n19+.38f*n7+.36f*n2+.32f*n1+.24f*n02,seen));
    t=mix(t,moss,.70f*smooth(.52f,.92f,wet+.22f*n19+.16f*n7+.10f*n2));
    t=mix(t,lichen,.55f*landcover::density(sat(.02f+.62f*shade*(.4f+.6f*wind)*smooth(8.f,120.f,up)),.26f*n19+.38f*n7+.40f*n2+.36f*n1+.26f*n02,seen));
    t=t*(1.f+.05f*n7+.07f*n2+.08f*n1+.07f*n02);
    c.herb=t;c.foliage=mix(c.foliage,V(.300f,.322f,.208f),.72f);
    // Where sea birds breed the ledges are white: steep rock near the water, on the side open to the sea.
    const F colony=smooth(.62f,.95f,o.storm+.30f*n310+.24f*n67)*smooth(3.f,8.f,up)*smooth(80.f,26.f,up)*smooth(.55f,1.1f,S);
    const F ledge=up*(1.f/5.6f)+.14f*n19+.05f*n7,below=ledge-floorF(ledge),kept=smooth(-.10f,.50f,.75f*n67+.70f*n7);      // 1 just under a ledge, 0 at the next one down. No ledge runs on along the whole cliff
    const F runs=smooth(.42f,1.f,below)*sat(.38f+.85f*n2+.80f*n1+.55f*n02),birds=colony*mix(F(.12f),runs*kept,smooth(2.2f,.5f,width));
    // Pale stone: small fresh breaks on the steepest faces. Lichen greys the faces turned from the sun.
    const F chip=smooth(.85f,1.35f,S)*landcover::density(F(.09f),.34f*n7+.44f*n2+.44f*n1+.30f*n02,seen);
    c.bedrock=mix(c.bedrock,V(.415f,.395f,.355f),.30f*hi(F(.12f)*smooth(.45f,.80f,S),chip));
    c.bedrock=mix(c.bedrock,lichen*.86f,.28f*landcover::density(.55f*shade,.26f*n19+.38f*n7+.40f*n2+.36f*n1+.26f*n02,seen)*smooth(6.f,14.f,up));
    c.bedrock=mix(c.bedrock,V(.700f,.688f,.630f),.62f*birds);
    // The waterline: weed, pale shells, black lichen, bare rock, then the first plants. The more open the coast, the wider.
    const F reach=1.0f+3.4f*o.storm,z=up+reach*(.24f*n19+.28f*n7+.24f*n2+.14f*n1);
    const F bare=ramp(2.6f*reach,1.35f*reach,z),dark=ramp(2.2f*reach,1.35f*reach,z)*ramp(.50f*reach,.85f*reach,z);
    const F shells=ramp(.95f*reach,.62f*reach,z)*ramp(.20f*reach,.42f*reach,z)*(.5f+.5f*sat(.5f+n7+.8f*n1)),weed=ramp(.42f*reach,.08f*reach,z)*sat(.62f+.55f*n7+.55f*n2+.4f*n1);
    c.bedrock=c.bedrock*(1.f-.36f*dark);c.bedrock=mix(c.bedrock,V(.400f,.386f,.340f),.42f*shells);c.bedrock=mix(c.bedrock,V(.212f,.184f,.092f),.82f*weed);
    const F left=1.f-bare;c.grass=c.grass*left;c.trees=c.trees*left;c.frost=c.frost*left;c.sward=c.sward*left;c.crowns=c.crowns*left;
    c.rock=c.rock+(1.f-c.rock)*bare;c.soilCover=hi(0.f,1.f-c.grass-c.trees-c.frost-c.rock);c.cover=c.grass+c.trees;
    const V floor=terrestrial::floorPower(c),now=mix(exposed,terrestrial::rootPower(floor),o.crag),all=terrestrial::rootPower(mix(floor,c.foliage*c.foliage,c.crowns));
    // Every other ray in the packet keeps each number it had.
    auto keep=[&](F& a,const F& b){a=sel(on,a,b);};auto keepV=[&](V& a,const V& b){a=V(sel(on,a.x,b.x),sel(on,a.y,b.y),sel(on,a.z,b.z));};
    c.albedo=all;keepV(c.albedo,before.albedo);keepV(c.herb,before.herb);keepV(c.foliage,before.foliage);keepV(c.bedrock,before.bedrock);
    keep(c.grass,before.grass);keep(c.trees,before.trees);keep(c.frost,before.frost);keep(c.sward,before.sward);keep(c.crowns,before.crowns);keep(c.rock,before.rock);keep(c.soilCover,before.soilCover);keep(c.cover,before.cover);
    share=o.crag;tone=t;
    return V(sel(on,now.x,exposed.x),sel(on,now.y,exposed.y),sel(on,now.z,exposed.z));
}
} // namespace rockCoast
