#pragma once
// The coast of land that no finer map knows. For some 6,000 years waves have cut the small rises near the sea and filled the small hollows with sand and
// mud, so low land meets the sea in one line of long curves, and no specks of land or water lie along it. What goes is the relief of 30 m to 2 km,
// where the land without it lies near the level of the sea; the higher that relief, the further up and down the shore it goes. Firm, broken land keeps
// its headlands and bays. Rivers, lakes and everything built keep the ground they were made on. The same function for a ray, a foot and a root.
// Included by fields.hpp after ground-relief.hpp.
namespace peri::shoreline {
// The profile that waves give loose ground: metres to add where the land would stand `high` over the sea, and in `rate` what they change by for each metre of `high`.
// lean: slope of the wide land; from it the distance to the water line. Above the line sand rises 7.5% to a crest 1.2 m over the land it lies on, below it falls 6% and ever less, with one bar
// some 130 m out, where the usual waves break. Steeper land gets a strip washed by waves too: up to 1.2 m are cut from its foot, and what falls lies before it as a shelf. 10 m up and 14 m down the old ground goes on.
inline F profile(F high,F lean,F& rate){
    const auto dry=high>0.f;const F s=lo(hi(lean,.012f),.35f),at=absF(high),x=at/s,m=sel(dry,F(.075f),F(.06f))-s,top=sel(dry,F(1.2f),F(5.f)),r=1.f/(1.f+absF(m)*x/top);
    const F off=(x-130.f)*(1.f/28.f),q=1.f/(1.f+off*off),bar=mask(1.1f*smooth(.045f,.02f,s),high<0.f);
    const F rise=m*x*r-bar*(q*q-.00197f),climb=(m*r*r+bar*(4.f/28.f)*off*(q*q*q))/s;      // .00197: the bar is nothing at the line
    const F t=sel(dry,sat((at-1.5f)*(1.f/8.5f)),sat((at-3.f)*(1.f/11.f))),left=1.f-t*t*(3.f-2.f*t),less=(6.f*t*(1.f-t))*sel(dry,F(1.f/8.5f),F(1.f/11.f));
    rate=climb*left-rise*less;const F all=rise*left;return sel(dry,all,0.f-all);
}
constexpr float HILLS=.6f;      // slope of the hills of 134 m to 1.7 km for a strength of 1
// head: metres over the sea. land, soil, grain: how far the bands of 134 m to 1.7 km with the ledges of the hard bed, the one of 30 m and those of 0.4 to 7 m stand above (+) or below their mean here. rough: strength of the first.
// wide: slope of all wider land. sand: how far this shore is loose ground; rolled: how far waves took its small humps. Returns the metres that are taken away. slope: with slopes asked, in: that of head; out: what to add to it.
template<bool slopes> inline F worn(const relief::Origin& built,V p,V n,F head,F land,F soil,F grain,F rough,F open,V wide,V landSlope,V soilSlope,V grainSlope,V& slope,F* sand=nullptr,F* rolled=nullptr){
    const F soft=open*smooth(.35f,.08f,rough);if(!any(soft>0.f))return F(0.f);
    const F rest=head-(land+soil),reach=2.f+110.f*rough,t=sat((absF(rest)-reach)/(2.2f*reach)),gone=1.f-t*t*(3.f-2.f*t);
    if(!any((soft>0.f)&((gone>0.f)|(absF(head)<14.f))))return F(0.f);      // the profile ends 14 m down and 10 m up
    V edge;const F here=soft*built.free(p,edge),w=here*gone;if(sand)*sand=here;
    // Further up the 30 m band is calmed already (ground-relief.hpp): only what that leaves is taken here. Sand that waves turn over keeps no small humps.
    const F lift=sat((rest-1.f)*(1.f/9.f)),left=1.f-(1.f-relief::SHARE)*lift*lift*(3.f-2.f*lift),wet=here*(.9f*smooth(8.f,3.f,absF(rest)));
    if(rolled)*rolled=wet;
    F out=w*(land+soil*left)+wet*grain,rate;
    // The hills that stay make the shore steeper than the wide land: without them the crest would rise at the water's edge as a step.
    const V side=wide-n*dot(n,wide);const F add=here*profile(head-out,sqrtF(dot(side,side)+sq(HILLS*rough*(1.f-w))+1.e-10f),rate);
    if constexpr(slopes){
        const F turn=sel(rest<0.f,F(6.f),F(-6.f))*t*(1.f-t)/(2.2f*reach);const V coarse=slope-landSlope-soilSlope,was=slope;
        slope=V(0.f)-(landSlope+soilSlope*left)*w-grainSlope*wet-coarse*(turn*here*(land+soil*left));slope=slope+(was+slope)*(here*rate);slope=slope-n*dot(n,slope);
    }
    return out-add;
}
}
