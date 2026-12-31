#pragma once
// Where snow lies on Pelagos. Included inside peri::geo after terrestrial.hpp.
// The map says how cold a region is and how much of it stays white. Here the ground says where: everything that keeps or melts snow is
// counted in degrees, and snow lies where degrees are left. Higher is colder; the sunny side, steep ground and bumps are warmer; hollows
// are colder. No noise: the edge is as sharp as the pixel can show, and what a pixel cannot show softens it by its spread.
// The degrees were measured on satellite pictures of the Alps, see planets/check/snow_degrees.py.
namespace snow {
constexpr float LAPSE=.00553f;       // degrees for a metre of height
constexpr float LINE=3.8f;           // sets the line so that as much land is white as before this rule
constexpr float SUN=3.f;             // from level to a wall that faces the noon sun, at 45 degrees of latitude
constexpr float STEEP=2.7f;          // for a slope of 1, up to a slope of 2
constexpr float FACE=2.8f;           // more on a whole mountain face steeper than 40 to 60 degrees: snow slides off it
constexpr float BEND=130.f;          // for a hollow with a curvature of 1/m, over about 100 m
constexpr float DEEP=1.3f;           // metres of old snow for each degree that is left
constexpr float SLIDES=1.9f;         // nothing holds on ground steeper than 62 degrees
// The bands of the land of 1734, 516 and 134 m bring theirs in Surface::hollow: snowBand in fields.hpp.

struct Ground {
    V n,slope;                       // up, and the slope of the ground here
    F face;                          // slope of the mountain face, without anything finer than 30 m
    F bend=F(0.f);                   // degrees from hollows (+) and bumps (-)
    F rise=F(0.f);                   // metres that stones and clods stand above the ground round them
    F tilts=F(0.f),heights=F(0.f);   // what the pixel cannot show: variance of slope and of height
    F pixel=F(0.f);                  // its width, metres
    F ribs=F(0.f),heaps=F(0.f),unseen=F(0.f);      // of the small shapes: added to the slope; metres of snow more (+) or less (-) than the mean; the variance of those that the pixel cannot show
};
// Shapes finer than the land's own waves, everywhere on the planet: a part of land-snow.hpp for ground that no sheet knows. Slides cut lanes down steep faces, so bare ribs stand between them. The wind heaps and strips
// what lies on the rest, in tails along its way. Mean 0, fixed to the planet; what a pixel cannot show stays as spread.
struct Shape {float metres,most;};
constexpr Shape LANES[]={{64.f,.36f},{21.f,.28f},{6.8f,.16f}};      // width; most: added to the slope
constexpr Shape HEAPS[]={{85.f,.16f},{28.f,.12f},{9.8f,.08f},{3.f,.05f},{.92f,.022f},{.28f,.009f}};      // length and height, metres
constexpr Shape SKIN[]={{12.f,.40f},{3.8f,.20f},{1.25f,.11f},{.35f,.022f},{.125f,.007f},{.033f,.0018f}};      // drifts across the wind, two sizes of sastrugi along it, and flakes
inline landcover9::Grain tails(const Frame& f,V p,V far,float metres,int salt){      // lumps drawn out to three times their length along `far`
    landcover9::Grain out{F(0.f),V(0.f)};
    for(float way:{0.f,-1.f,1.f}){const auto g=landcover9::fabric::surface<true>(f,p+far*way,metres,salt);out.value=out.value+g.value;out.grad=out.grad+g.grad;}
    out.value=out.value*1.1f;out.grad=out.grad*(1.1f/metres);return out;
}
// The wind of the planet's three belts: from the east below 30 degrees and over 60, from the west between; it blows round what is steep and faster high up. Length: 0 to 1.
inline V wind(V n,V slope,F above){
    const F s=n.y,c=sqrtF(hi(1.e-6f,1.f-s*s)),two=2.f*s*c,six=sel(s<0.f,F(-1.f),F(1.f))*(3.f*two-4.f*two*two*two);      // sine of six times the latitude
    const V east=V(n.z,F(0.f),0.f-n.x)*(1.f/c),pole=(V(0.f,1.f,0.f)-n*s)*(sel(s<0.f,F(-1.f),F(1.f))*(1.f/c)),blows=(pole*-.45f-east)*six;
    const F steep=dot(slope,slope),strong=lo(1.f,.35f+.5f*sqrtF(absF(six))+above*(1.f/6000.f));
    const V round=blows-slope*(dot(blows,slope)*(1.f/(.09f+steep)));return round*(strong/sqrtF(dot(round,round)+1.e-4f));
}
// Degrees left before stones and hollows count. share, celsius: the map's snow and yearly warmth; above: metres over the map's own height.
inline F spare(const Ground& q,F share,F celsius,F above){
    const F s2=dot(q.slope,q.slope)+q.tilts,face=sqrtF(sq(q.face)+q.tilts*(q.pixel/(q.pixel+30.f)));
    return 6.f*share-LINE+lo(0.f,-2.f-celsius)+hi(0.f,-12.f-celsius)+LAPSE*above
        -2.f*SUN*q.n.y*q.slope.y/sqrtF(1.f+s2)-STEEP*lo(2.f,sqrtF(s2))-FACE*sat((face-.8f)*(1.f/.9f));
}
inline F cover(const Ground& q,F degrees){
    const F steep=sqrtF(dot(q.slope,q.slope)+q.tilts)+q.ribs;
    const F left=degrees+hi(-1.5f,lo(1.5f,q.bend))-(STEEP+FACE/.9f)*q.ribs+(q.heaps-q.rise)*(1.f/DEEP);
    // Spread in the pixel. One of some hundred metres holds sunny and shaded sides and what showers and wind left unevenly: a good degree. Tilts finer than the snow is deep are filled, so they count only from pixels of some 10 m on.
    const F spread=sqrtF(4.e-4f+7.4f*q.tilts*(q.pixel/(q.pixel+10.f))+sq(steep*q.pixel*(.5f*LAPSE))+q.heights*(LAPSE*LAPSE)+1.2f*smooth(30.f,600.f,q.pixel)+(q.unseen+lo(q.heights,.36f))*(1.f/(DEEP*DEEP)));
    const F lies=ease(sat(.5f+left/(4.48f*spread))),width=.25f+sqrtF(.35f*q.tilts);
    return lies*(1.f-ease(sat(.5f+(steep-SLIDES)/(2.f*width))));
}
// The small shapes at p, for the edge of the snow.
inline void shape(Ground& q,const Frame& f,V p,F above){
    const F steep=len(q.slope),cut=smooth(.45f,.85f,steep);const V fall=q.slope*(-1.f/hi(steep,.05f)),blows=wind(q.n,q.slope,above),aside=cross(q.n,blows);F ribs(0.f),group(1.f);V at=p;int salt=430;
    for(const Shape& k:LANES){
        salt++;const F seen=smooth(.5f*k.metres,.25f*k.metres,q.pixel)*cut;if(!any(seen>0.f))continue;
        const F rib=tails(f,p,fall*(1.05f*k.metres),k.metres,salt).value;ribs=ribs+k.most*seen*group*rib;group=group*mix(F(.5f),smooth(-.25f,.4f,rib),seen);
    }
    for(const Shape& k:HEAPS){
        salt++;const F seen=smooth(.5f*k.metres,.25f*k.metres,q.pixel);q.unseen=q.unseen+.16f*sq(k.most)*(1.f-seen*seen);if(!any(seen>0.f))continue;
        const F heap=tails(f,at,blows*(.75f*k.metres),k.metres,salt).value;q.heaps=q.heaps+k.most*seen*heap;
        at=at+aside*(heap*seen*(.15f*k.metres));      // each size leans on the one above, so no rows stand in line
    }
    q.ribs=ribs;
}
// The skin of the snow where it lies deep: what the light sees of drifts, sastrugi and flakes, as a slope.
inline V skin(const Frame& f,V p,V n,V slope,F above,F pixel,F deep){
    V tilt(0.f);if(!any((deep>0.f)&(pixel<6.f)))return tilt;
    const V blows=wind(n,slope,above),across=cross(n,blows);const F strong=len(blows);F crest(1.f);V at=p;int salt=440;
    for(const Shape& k:SKIN){
        salt++;const F seen=smooth(.5f*k.metres,.25f*k.metres,pixel)*deep;if(!any(seen>0.f))continue;
        const auto g=tails(f,at,(k.metres>10.f?across:k.metres>1.f?blows:V(0.f))*(.75f*k.metres),k.metres,salt);at=at+across*(g.value*seen*(.15f*k.metres));
        tilt=tilt+(g.grad-n*dot(g.grad,n))*(k.most*seen*crest*(k.metres>1.f?strong*strong:.4f+.6f*strong));if(k.metres>10.f)crest=mix(F(.6f),.35f+.9f*smooth(-.3f,.6f,g.value),seen);      // the wind packs and carves the crests most
    }
    return tilt;
}
// Bare ice that dries away in sun and wind has cups with sharp rims, from a hand to some metres wide. bare: share of it.
constexpr Shape CUPS[]={{14.f,.30f},{3.1f,.10f},{.75f,.035f},{.21f,.013f}};
inline V scallops(const Frame& f,V p,V n,F pixel,F bare){
    V tilt(0.f);int salt=450;
    for(const Shape& k:CUPS){
        salt++;const F seen=smooth(.5f*k.metres,.25f*k.metres,pixel)*bare;if(!any(seen>0.f))continue;
        const auto g=landcover9::fabric::surface<true>(f,p,k.metres,salt);tilt=tilt-(g.grad-n*dot(g.grad,n))*(1.7f*k.most/k.metres*seen*g.value*(1.f/(absF(g.value)+.1f)));
    }
    return tilt;
}
// Curvature of the stored mountains over about 100 m, or over a pixel that is wider, 1/m.
inline F curve(const Frame& f,V p,F pixel){
    F sum(0.f);
    if(!ranges::enabled()||!f.solved.count)return sum;
    f.solved.each(p,[&](const ranges::Origin::Local& a,F du,F dv){
        const auto& q=*a.q;int first=0;while(first+1<q.levels&&q.cell*double(1<<first)<50.)first++;
        const float top=float(q.levels-1);
        F wide=pixel*float(1.25/(q.cell*double(1<<first))),l=float(first);
        for(int z=first+1;z<q.levels;z++){const auto on=wide>2.f;l=sel(on,l+1.f,l);wide=sel(on,wide*.5f,wide);}
        const F part=mask(sat(wide-1.f),l<top-.5f);
        F u,v,b[3];ranges::Origin::level<true>(a,l,du,dv,u,v,b);F here=b[0]+b[2];
        if(any(part>0.f)){ranges::Origin::level<true>(a,lo(top,l+1.f),du,dv,u,v,b);here=mix(here,b[0]+b[2],part);}
        sum=sum+here;
    });
    return sum;
}
// Lays the snow on one column and gives the ground it leaves back to what grows and lies there. Returns the lanes that changed.
inline Mask lay(terrestrial::Column& c,const Frame& f,const Surface& s,V n,F h,V p,F pixel){
    const V bed=s.bedGradient-n*dot(n,s.bedGradient),all=s.normal-n*dot(n,s.normal);
    Ground q{n,(bed+all)*.5f,len(bed)};
    q.tilts=s.slopeVariance;q.heights=s.heightVariance;q.pixel=pixel;q.rise=s.foldRise+1.18f*s.standing;
    F stay(0.f);const F old=c.frost,degrees=spare(q,old,c.temperature,h-7790.f-c.elevation);
    const F map=smooth(3000.f,12000.f,pixel);         // a pixel as wide as a cell of the map shows what the map says
    const Mask land=(h>7790.f)&(map<1.f);
    landsheet::Here here;if(landsheet::on())here=f.landSheet.at(p,pixel);
    if(!any(land&((degrees>-3.f)|(old>0.f)|(here.inside>0.f))))return 0;
    if(any(land&(degrees>-4.f)&(degrees<8.f))){q.bend=BEND*curve(f,p,pixel)+s.hollow;shape(q,f,p,h-7790.f);}
    c.frost=sel(land,mix(cover(q,degrees),old,map),old);
    if(any(here.inside>0.f)){      // the sheet says how deep it lies in the cell: a thin fall leaves gaps, and it slides off steep ground
        c.frost=mix(c.frost,mask(s.snow*(1.f-c.trees),h>7790.f),here.inside);c.white=mix(c.white,s.snow,here.inside);stay=here.inside;
    }
    const F wood=stay*c.trees,open=hi(0.f,1.f-c.frost-wood)/hi(.04f,1.f-old-wood),stems=mix(open,F(1.f),stay),steep=smooth(.5f,1.f,len(q.slope));
    c.trees=c.trees*stems;c.grass=c.grass*open;c.sward=c.sward*open;c.crowns=lo(1.f,c.crowns*stems);c.rock=c.rock*open;c.cover=c.trees+c.grass;
    const F bare=hi(0.f,1.f-c.frost-c.cover-c.rock);      // where the map knew only snow there is rock on steep ground and soil on level ground
    const F fresh=hi(0.f,bare-c.soilCover*open);c.rock=c.rock+fresh*steep;c.soilCover=bare-fresh*steep;
    return land&(absF(c.frost-old)>0.f);
}
// The same snow at the root of one plant.
inline float at(const Frame& f,Vec slope,Vec face,double metres){
    const V n(f.up);const auto c=terrestrial::sample<true>(n,climate::sample(n),ecology::region(n));
    Ground q{n,V(slope),len(V(face))};q.bend=BEND*curve(f,V(0.f),F(0.f));
    for(int k=0;k<3;k++)q.bend=q.bend-F(snowBand[k]*float(f.layers[k+6].origin-double(spectra[0][k+6].mean)));
    return cover(q,spare(q,c.frost,c.temperature,F(float(metres))-c.elevation)).v[0];
}
} // namespace snow
