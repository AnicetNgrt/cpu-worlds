#pragma once
// Included after closure.hpp inside peri::geo. Restore the woody and
// small-plant fractions before resolving the same population into stems.
namespace alluvial {
inline Site<F> influence(const Frame& f,const Surface& s,const ecology::Field& g,V n,F h,V p,F distance){
    auto r=at(f,s,p,distance);
    V gradient=s.bedGradient;
    substrate(r,smooth(1.228f,.709f,len(gradient-n*dot(n,gradient))),h);
    return establish(g,r);
}
inline F restore(ecology::Field& g,const Frame& f,const Surface& s,V n,F h,V p,F distance){
    if(!active()||(!f.chart.active&&!any((s.lake>0.f)|(s.riverCover>0.f))))return F(0.f);
    auto r=influence(f,s,g,n,h,p,distance);
    assemble(g,r);
    return r.available;
}
// With each seed tested against 1/width^2, only width times height
// in the oblique projection changes. Apply precisely the same age
// moment as crownPopulation::distribution, including covariances.
inline void competition(crownPopulation::Mixture& a,const ecology::Field& g,F latitude,F h,F grant){
    F alpine=ease(sat((h-8110.f)*(1.f/1580.f)+.78f*absF(latitude)-.19f));
    auto p=timber::habit(ecology::reserve(g),ecology::drought(g),smooth(.117f,.732f,g.tree()),alpine,F(1));
    F ratio=p.width/occupiedWidth(p.width,grant);
    a.stretch=a.stretch*ratio;a.needles=a.needles*ratio;a.forks=a.forks*ratio;
}
inline F potential(F trees,F rock,F frost){
    return smooth(0.f,.04f,trees)*smooth(.58f,.16f,rock)*smooth(.54f,.09f,frost);
}
inline V roots(terrestrial::Column& c,V exposed,const Frame& f,const Surface& s,V n,F h,F* recruitment=nullptr,V p=V(0),F distance=0.f){
    if(!active()||(!f.chart.active&&!any((s.lake>0.f)|(s.riverCover>0.f))))return exposed;
    auto r=influence(f,s,c.guilds,n,h,p,distance);
    auto activeLanes=r.change()>0.f;
    if(!any(activeLanes))return exposed;
    if(recruitment)*recruitment=r.available;
    V old=terrestrial::floorPower(c);
    F base=c.trees;
    F free=hi(0.f,1.f-c.rock-c.frost-base);
    F gain=r.available*potential(base,c.rock,c.frost);
    F forest=base*(1.f-r.loss)+gain*free;
    F grass=c.grass*(1.f-gain);
    F gap=hi(0.f,1.f-c.rock-c.frost-forest-grass);
    grass=grass+r.reed*gap;
    c.trees=sel(activeLanes,forest,c.trees);
    c.grass=sel(activeLanes,grass,c.grass);
    c.cover=c.grass+c.trees;
    c.soilCover=sel(activeLanes,hi(0.f,gap*(1.f-r.reed)),c.soilCover);
    assemble(c.guilds,r);
    c.moisture=c.moisture+(1.f-c.moisture)*sat(r.available+r.reed);
    c.dry=c.dry*(1.f-r.available);
    c.herb=mix(c.herb,V(.175f,.383f,.187f),r.reed);
    // Keep the integrated inherited bed where no species, roots or
    // exposed floor changed. Transfer only the changed surface power.
    V bed=exposed*exposed+(terrestrial::floorPower(c)-old);
    bed=V(hi(0.f,bed.x),hi(0.f,bed.y),hi(0.f,bed.z));
    auto stand=terrestrial::stand(c,n,h);
    F crowns=terrestrial::projected(c.guilds,c.trees,terrestrial::shelter(h,biosphere::latitude(n)),stand.section);
    F transfer=smooth(0.f,.21f,sat(gain+r.loss));
    c.crowns=mix(c.crowns,crowns,transfer);
    c.foliage=mix(c.foliage,stand.pigment,transfer);
    c.albedo=sel(activeLanes,terrestrial::rootPower(mix(bed,c.foliage*c.foliage,c.crowns)),c.albedo);
    return sel(activeLanes,terrestrial::rootPower(bed),exposed);
}
} // namespace alluvial
