#pragma once
// The coast of land that no finer map knows. For some 6,000 years waves have cut the small rises near the sea and filled the small hollows with sand and
// mud, so low land meets the sea in one line of long curves, and no specks of land or water lie along it. What goes is the relief of 30 m to 2 km,
// where the land without it lies near the level of the sea; the higher that relief, the further up and down the shore it goes. Firm, broken land keeps
// its headlands and bays. Rivers, lakes and everything built keep the ground they were made on. The same function for a ray, a foot and a root.
// Included by fields.hpp after ground-relief.hpp.
namespace peri::shoreline {
// How the shore of low land is laid out, by the sand there is. Waves carry sand away from capes and leave it in bays, so a cape shows bare rock and boulders and a bay a wide beach.
// beach: metres of dry sand from the water line to the first dune; full: 0 where there is none, 1 where it covers the shore; tall: height of the first dune, metres. Bar: how much sand the swell keeps in shallow water.
struct Sand {F beach,full,tall,bar;};
// bay: -1 at the head of a cape, 1 in the middle of a bay. lean: slope of the land: a gentle floor keeps what a steep one loses to the deep. gap: 1 where the dune stands whole, 0 where the wind has blown through it.
inline Sand sand(F bay,F lean,F gap){
    const F kept=smooth(-.55f,.75f,bay)*(.35f+.65f*smooth(.07f,.015f,lean)),beach=150.f*kept;
    // A dune needs dry sand. Its crest dwindles to nothing where that strip narrows.
    // Swell carries sand much farther around the capes. A bar that ended at
    // the edge of the dry beach would cut off the breakers in a straight line.
    const F full=smooth(2.f,16.f,beach),bar=smooth(-1.1f,.6f,bay);
    return {beach,full,full*(1.1f+4.4f*smooth(20.f,110.f,beach))*(.45f+.55f*gap),bar};
}
// The profile that waves give loose ground: metres to add where the land would stand `high` over the sea, and in `rate` what they change by for each metre of `high`.
// lean: slope of the land; from it the distance to the water line. Above the line sand rises 7.5% to a crest 1.2 m over the land it lies on, a bare shore 30% to a bank of 1.6 m; below it the floor falls 6% and ever less, with one bar
// some 130 m out, where the usual waves break. Steeper land gets a strip washed by waves too: up to 1.2 m are cut from its foot, and what falls lies before it as a shelf. 10 m up and 14 m down the old ground goes on.
// Behind the beach stands the dune that its dry sand has made, and an older, lower one 65 m further. ridge: what of the first height lies here, 0..1. inland: metres from the water line, below 0 at sea.
inline F profile(F high,F lean,const Sand& sand,F& rate,F& ridge,F& inland){
    const auto dry=high>0.f;const F s=lo(hi(lean,.012f),.35f),at=absF(high),x=at/s,m=sel(dry,mix(F(.30f),F(.075f),sand.full),F(.06f))-s,top=sel(dry,mix(F(1.6f),F(1.2f),sand.full),F(5.f)),r=1.f/(1.f+absF(m)*x/top);
    inland=sel(dry,x,0.f-x);
    const F off=(x-130.f)*(1.f/28.f),q=1.f/(1.f+off*off),bar=mask(1.1f*smooth(.045f,.02f,s)*sand.bar,high<0.f);
    const F from=x-sand.beach-20.f,side=sel(from<0.f,F(1.f/13.f),F(1.f/24.f)),one=from*side,two=(from-65.f)*(1.f/26.f),q1=1.f/(1.f+one*one),q2=1.f/(1.f+two*two),flat=mask(smooth(.10f,.05f,s),dry&(sand.tall>0.f)),edge=smooth(0.f,14.f,x);
    ridge=flat*edge*hi(q1*q1+.55f*q2*q2-.01f,0.f);
    const F grows=mask(-4.f*sand.tall*flat*edge*(one*side*(q1*q1*q1)+(.55f/26.f)*two*(q2*q2*q2)),ridge>0.f);
    const F rise=m*x*r-bar*(q*q-.00197f)+sand.tall*ridge,climb=(m*r*r+bar*(4.f/28.f)*off*(q*q*q)+grows)/s;      // .00197: the bar is nothing at the line
    const F t=sel(dry,sat((at-1.5f)*(1.f/8.5f)),sat((at-3.f)*(1.f/11.f))),left=1.f-t*t*(3.f-2.f*t),less=(6.f*t*(1.f-t))*sel(dry,F(1.f/8.5f),F(1.f/11.f));
    rate=climb*left-rise*less;const F all=rise*left;return sel(dry,all,0.f-all);
}
// How hard the rock is: a band of 1.7 km and one of 5.6 km, metres as in fieldspec.hpp, each to its own size.
constexpr float NEAR=.65f/150.f,WIDE=.45f/450.f;
inline F hardness(F near,F far){return near*NEAR+far*WIDE;}
constexpr float HILLS=.6f;      // slope of the hills of 134 m to 1.7 km for a strength of 1
// What the shore is made of here, for the colours, the plants and the stones. share: how far this law holds here; sand: share of ground that waves keep covered with it; rolled: how far they took the small humps; stones: boulders of a cape without sand;
// piled: metres of wind-blown sand; inland: metres from the end of the beach, where the first dune begins, up the land (below 0 on the beach and at sea); FAR away from low shores.
constexpr float FAR=1.e5f;
struct Made {F share=F(0.f),sand=F(0.f),rolled=F(0.f),stones=F(0.f),piled=F(0.f),inland=F(FAR);};
// head: metres over the sea. land, soil, grain: how far the bands of 134 m to 1.7 km with the ledges of the hard bed, the one of 30 m and those of 0.4 to 7 m stand above (+) or below their mean here. rough: strength of the first.
// hard: how hard the rock is, from the bands of 1.7 and 5.6 km themselves, about -1 to 1, by the same cause that made hills of them where the land was lifted; hardSlope: its change along the ground.
// wide: slope of all wider land. Returns the metres that are taken away. slope: with slopes asked, in: that of head; out: what to add to it.
template<bool slopes> inline F worn(const relief::Origin& built,V p,V n,F head,F land,F soil,F grain,F rough,F open,F hard,V hardSlope,V wide,V landSlope,V soilSlope,V grainSlope,V& slope,Made& made){
    const F soft=open*smooth(.35f,.08f,rough);const auto low=(soft>0.f)&(absF(head)<140.f);if(!any(low))return F(0.f);
    const V side=wide-n*dot(n,wide);const F plain=sqrtF(dot(side,side)+1.e-10f),shift=190.f*lo(plain,.045f);
    // The reach takes in the ground between the old line and the new one: with less the land would fold back there and leave specks of water.
    const F rest=head-(land+soil+grain),reach=2.f+110.f*rough+.7f*shift,t=sat((absF(rest)-reach)/(2.2f*reach)),gone=1.f-t*t*(3.f-2.f*t);
    const auto active=low&((gone>0.f)|(absF(head)<14.f));if(!any(active))return F(0.f);      // the profile ends 14 m down and 10 m up
    V edge;const F here=mask(soft*built.free(p,edge),active),w=here*gone;
    // Further up the 30 m band is calmed already (ground-relief.hpp): only what that leaves is taken here.
    const F lift=sat((rest-1.f)*(1.f/9.f)),left=1.f-(1.f-relief::SHARE)*lift*lift*(3.f-2.f*lift);
    // Waves have worn soft rock back and left the hard as capes: the line lies up to 190 m further out or in. That far the sea has moved over a floor of the slope that the land has.
    const F cape=shift*hard;const V bent=side+(hardSlope-n*dot(n,hardSlope))*shift;
    const F lean=sqrtF(hi(dot(bent,bent),.12f*sq(plain))+sq(HILLS*rough*(1.f-w)));
    const F level=rest+land*(1.f-w)+cape*w,wet=here*(.9f*smooth(8.f,3.f,absF(level)));      // Sand that waves turn over keeps no small humps: at the line as it lies now
    // A ray outside the reach of the sea keeps its own ground even
    // when the next ray in the packet lies on the shore. Beyond the
    // rolled sand the salt follows the extent of the eroded headland.
    made.share=here*hi(gone,smooth(14.f,8.f,absF(head)));made.rolled=wet;const F going=land-cape,out=w*(going+soil*left)+wet*grain,gap=sat((soil+.8f)*(1.f/1.6f));F rate,ridge,inland;
    // The hills that stay make the shore steeper than the wide land: without them the crest would rise at the water's edge as a step.
    const F bay=.45f*smooth(.20f,.05f,rough)-hard;      // flat country has little rock to show: its capes keep some sand
    Sand lies=sand(bay,lean,gap*gap*(3.f-2.f*gap));// The beach is laid by the land without its small humps: the edge of the sand would run round each of them.
    const F bare=smooth(8.f,1.f,lies.beach);
    // Past the reach of the waves a hollow between the hills may lie as low as a beach: its way to the sea is that of the wide land round it, so it has no dune and keeps the soil and the plants of that land.
    const F pit=mask(smooth(1.f,.7f,gone),rest>0.f);lies.tall=lies.tall*(1.f-pit);
    const F add=here*profile(level,lean,lies,rate,ridge,inland),from=inland-lies.beach+70.f*bare+lo(hi(4.f*soil,-12.f),12.f),near=sel(inland<0.f,lo(inland,from),from),strand=mix(near,hi(near,rest/hi(plain,.003f)-lies.beach),pit);      // a cape without sand has no dunes: its land begins with the shrubs
    // Under water the waves spread the sand far past the end of a bay: its floor goes over into the bare one of a cape across half a kilometre, not at a line; on the way it lies in the hollows, and the humps are rock.
    made.inland=sel(made.share>0.f,strand,F(FAR));made.piled=here*lies.tall*ridge;made.sand=made.share*mix(lies.full,.25f+.75f*smooth(-1.1f,.6f,bay-.35f*lo(hi(soil,-1.5f),1.5f)),smooth(-10.f,-70.f,inland))*smooth(6.f,-6.f,strand);made.stones=made.share*.4f*bare*smooth(34.f,8.f,absF(inland));
    if constexpr(slopes){
        const F turn=sel(rest<0.f,F(6.f),F(-6.f))*t*(1.f-t)/(2.2f*reach);const V coarse=slope-landSlope-soilSlope;
        slope=V(0.f)-(landSlope-hardSlope*shift+soilSlope*left)*w-grainSlope*wet-coarse*(turn*here*(going+soil*left));slope=slope+(bent+landSlope*(1.f-w))*(here*rate);slope=slope-n*dot(n,slope);
    }
    return out-add;
}
}
