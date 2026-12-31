#pragma once
// Skins of the ocean capital: walls with storeys and windows, decks with streets and lamps, gardens, cables. Surface properties and own light only.
// One rule for near and far: each pattern fades into its own MEAN when a pixel gets wider than it. What shines from orbit is the mean of these very lamps.
// These are bare structure only: roots, arches, ribs, petals. NO windows and NO light in here: light comes from the kit's rooms and lamps alone.
#include "../structure/skin.hpp"
#include "civ-fine-ground.hpp"
#include "../coast/coats.hpp"
#include <cstdlib>
namespace civ::sea {
enum {Sea0=200,SeaDeck=208,SeaGarden=209,SeaCable=210,SeaWeed=211,SeaSalt=212,SeaHard=213,SeaTone=214,Tones=6,SeaCrown=SeaTone+5*Tones,SeaPool,SeaSlate,SeaSett=SeaSlate+5,SeaFlag,SeaCrop,SeaCropEnd=SeaCrop+6,SeaThatch=SeaCropEnd,SeaWet=SeaThatch+coast::Skins,SeaPile=SeaWet+2,SeaEnd};       // Sea0..Sea0+7: eight walls
inline bool bare(){static const bool b=[]{const char* e=std::getenv("PERI_CIV_SEASOIL");return !e||*e!='0';}();return b;}      // no painted plants: soil and stone until the planet's own plants stand here. 0 = the painted green of the first version
inline bool ours(int m){return m>=Sea0&&m<SeaEnd;}
struct Look {Surface s;P glow{0,0,0};};                          // glow: linear, 1 = a white surface under 250 lux
inline P wallOf(int k){static const P c[8]={{.44,.36,.26},{.35,.335,.31},{.56,.51,.43},{.28,.225,.18},{.17,.18,.185},{.40,.22,.14},{.22,.30,.27},{.50,.43,.33}};return c[k&7];}      // sandstone, concrete, lime, tuff, basalt, fired clay, old copper, pale earth
// Stones by district, five each: main wall, second wall, accent, plinths and trim, paving. Pale limestone, coral, copper green, ochre, dark basalt, white with slate blue.
inline P toneOf(int i){static const P c[5*Tones+5]={
    {.60,.56,.48},{.49,.45,.37},{.64,.61,.55},{.35,.34,.31},{.40,.38,.33},
    {.55,.27,.19},{.60,.41,.31},{.45,.165,.115},{.47,.41,.35},{.37,.29,.24},
    {.29,.41,.34},{.50,.51,.43},{.16,.32,.28},{.29,.29,.25},{.31,.32,.28},
    {.58,.385,.165},{.60,.50,.33},{.46,.24,.10},{.38,.32,.23},{.41,.34,.23},
    {.085,.088,.095},{.165,.166,.172},{.33,.30,.265},{.052,.054,.060},{.145,.146,.150},
    {.63,.62,.585},{.52,.35,.275},{.185,.26,.34},{.40,.385,.35},{.41,.40,.375},
    {.225,.230,.238},{.300,.300,.300},{.40,.365,.32},{.150,.152,.158},{.285,.285,.285}};return c[i];}      // the last five: SeaSlate, a mid-grey slate for the blossom's own quarters, where basalt reads as a hole
inline P lampOf(double r){return r<.62?P{1,.70,.40}:r<.86?P{1,.84,.64}:r<.95?P{.70,.86,1}:P{1,.42,.30};}
inline const P lampMean{.955,.735,.484};                          // mean of lampOf over r
inline Look look(int mat,P p,P n,double px,unsigned id,bool night){
    using namespace skin;Look o;Surface& s=o.s;s.flat=s.normal=n;s.rough=.85;
    const auto lerp=[](P a,P b,double t){return a+(b-a)*t;};
    if(mat>=SeaThatch&&mat<SeaWet){                              // the harbour towns: the colour belongs to the house (coats.hpp), the structure to the material; p.y is the height over the floor
        const int m=mat-SeaThatch;const coast::Coats& all=coast::Coats::it();building_::C c=all.of(m,id);const bool side=std::abs(n.x)>std::abs(n.z);const double a=side?p.z:p.x,b=p.y,spot=.5+keep(.7,px)*(noise(a/.7,b/.6,id+5)-.5);s.rough=all.rough[m];const P along=side?P{0,0,1}:P{1,0,0};double tilt=0,k=1;
        building_::Where w;w.spot=spot;w.up=m<=coast::SkMetal;
        // A joint narrower than a pixel: it widens with the pixel and pales by the same measure, so its darkness in sum stays the same
        const auto seam=[&](double far,double half,double pitch){const double h=std::clamp(px*.75,half,std::max(half,pitch*.5));return half/h*(1-soft(far/(2*h)));};
        if(m==coast::SkDeck){const int K=int(std::floor(p.x/64+.5));const double al=p.x-64*K,far=std::max(0.,p.z),f=keep(.2,px);const building_::C q=all.tab[m][unsigned(K)%128u];const P mean{all.deck.x,all.deck.y,all.deck.z},own{q.x,q.y,q.z};      // coast::deckAt: p is along the plank, over it, and from its edge
            k=(1+.70*keep(.02,px)*(noise(al/.7,far/.009,unsigned(K))-.5)+.24*keep(.12,px)*(noise(al/.8,far/.035,unsigned(K)+3u)-.5)+.40*keep(.5,px)*(noise(al/.45,far/.2,unsigned(K)+5u)-.5))*(1-.75*seam(far,.004,.2));s.colour=(mean+(own-mean)*f)*k;s.rough=.8;return o;}
        if(m==coast::SkEarth){const double big=noise(p.x/.9,p.z/.9,5)-.5,mid=noise(p.x/.16,p.z/.16,6)-.5,fine=noise(p.x/.022,p.z/.022,7)-.5,peb=noise(p.x/.045,p.z/.045,8);k=1+.42*keep(.9,px)*big+.24*keep(.16,px)*mid+.26*keep(.022,px)*fine+.45*keep(.045,px)*soft((peb-.80)/.08);s.colour=P{c.x,c.y,c.z}*k;s.rough=.95;return o;}      // trodden soil with small stones in it
        if(m==coast::SkThatch){const double f=keep(.014,px),g=keep(.06,px),big=keep(.5,px),t=noise(a/.05,b/.9,id+1)-.5,row=b/.46+.30*noise(a/.10,b/3.,id+4),saw=row-std::floor(row);      // straw combed down the slope: single stalks, bundles, and the faint shadow under each layer
            k=1+f*.75*(noise(a/.011,b/.45,id+2)-.5)+g*.5*t+big*.35*(noise(a/.4,b/1.4,id+3)-.5)-.16*keep(.3,px)*(1-soft(saw/.16));tilt=.7*g*t;
            // a roof ages in patches: bundles laid at different times, grey where the rain runs, moss, a mended piece here and there; each fades to its own mean
            const int course=int(std::floor(row)),bundle=int(std::floor(a/.34+.5*rnd(course,14,id)));k*=1+.26*keep(.34,px)*(rnd(bundle,course,id+15)-.5)+.20*keep(.46,px)*(rnd(course,13,id)-.5);
            const double kp=keep(1.2,px),grey=kp*soft((noise(a/1.9,b/1.3,id+11)-.42)*5)+(1-kp)*.6,moss=kp*soft((noise(a/1.1,b/.8,id+12)-.64)*7)+(1-kp)*.12;c=building_::mix(c,building_::C{.25,.23,.19},.50*grey);c=building_::mix(c,building_::C{.12,.145,.062},.55*moss);
            const int pa=int(std::floor(a/1.5+rnd(3,17,id))),pb=int(std::floor(b/.95));if(rnd(pa,pb,id+16)<.07)c=building_::mix(c,building_::C{.46,.36,.18},.6*kp);}
        else if(m==coast::SkShingle||m==coast::SkTile){const bool tile=m==coast::SkTile;const double W=tile?.21:.17,f=keep(W,px);const int row=int(std::floor(b/.19));const double x=a/W+rnd(row,3,id);const int i=int(std::floor(x));const double u=x-i,e=rnd(i,row,id)-.5,gap=seam(std::min(u,1-u)*W,.0035,W),butt=seam(b-row*.19,.008,.19);      // butt: the shadow under the lower edge of each course
            k=(1+f*(tile?.34:.55)*e)*(1-.6*gap)*(1-.6*butt)*(tile?1:1+.35*keep(.03,px)*(noise(a/.014,b/.5,id+9)-.5));if(tile)tilt=.55*f*(2*u-1);}
        else if(m==coast::SkMetal){const double W=.48,u=a/W-std::floor(a/W),f=keep(W,px);k=1-.35*seam(std::min(u,1-u)*W,.009,W)+.12*(rnd(int(std::floor(a/W)),1,id)-.5)*f;s.metal=.25;}
        else if(m==coast::SkPlaster){k=1+.22*grain(a,b,1.6,6,px,id+2);w.foot=std::max(0.,b);}
        else if(m==coast::SkBoard){      // sawn boards, upright: each has its own width, tone and wear; joints of unequal width, some boards pieced, nails with a rust run below them; all of it fades to the same mean with distance
            const double W=.20,f=keep(W,px);const auto rim=[&](int q){return (q+.60*(rnd(q,61,id)-.5))*W;};int i=int(std::floor(a/W));if(a<rim(i))--i;else if(a>=rim(i+1))++i;const double lo=rim(i),hi=rim(i+1),u=(a-lo)/(hi-lo),near_=std::min(a-lo,hi-a),g=rnd(a-lo<hi-a?i:i+1,62,id);
            const double cut=.7+1.5*rnd(i,63,id);const bool pieced=rnd(i,64,id)<.35;const int own=pieced&&b>cut?i+4001:i;const double e=rnd(own,7,id)-.5,gap=seam(near_,.0018+.0050*g*g,W),butt=pieced?seam(std::abs(b-cut),.002,W):0;
            k=(1+.62*e*f+.34*keep(.03,px)*(noise(a/.012,b/.8,id+unsigned(own))-.5)+.26*keep(.09,px)*(noise(a/.045,b/1.3,id+unsigned(own)+7u)-.5))*(1-.80*gap)*(1-.6*butt*f);
            if(rnd(own,65,id)<.08*f){const building_::C bare_=building_::timber(all.site.wood).grey;c={bare_.x,bare_.y,bare_.z};}      // a board put in later, never painted
            const double kn=keep(.012,px);if(kn>0){const double r=b/.85,y=(r-std::floor(r))*.85-.30,x=std::min(std::abs(a-lo-.03),std::abs(hi-a-.03));if(std::hypot(x,y)<.0055)k*=1-.6*kn;else if(y<0&&y>-.16)k*=1-.22*kn*soft(1-x/.009)*(1+y/.16);}
            tilt=f*(.20*(2*u-1)+.10*(rnd(own,66,id)-.5));w.spot=std::clamp(w.spot+.55*(rnd(own,67,id)-.5)*f,0.,1.);w.foot=std::max(0.,b);w.edge=std::max(px,near_);}
        else{const double W=m==coast::SkTrim?.40:.17;const int i=int(std::floor(a/W));const double u=a/W-i,f=keep(W,px),gap=seam(std::min(u,1-u)*W,.0025,W);
            k=(1+.20*(rnd(i,7,id)-.5)*f+.30*keep(.03,px)*(noise(a/.013,b/.7,id+unsigned(i))-.5))*(m==coast::SkTrim?1:1-.6*gap);w.foot=std::max(0.,b);w.edge=std::max(px,std::min(u,1-u)*W);}
        c=building_::worn(all.site,m<=coast::SkMetal?int(building_::Roof):m==coast::SkPlaster?int(building_::Plastered):int(building_::Door),c,w);s.colour=P{c.x,c.y,c.z}*k;if(tilt!=0)s.normal=(n+along*tilt).unit();return o;}
    if(mat>=SeaWet&&mat<SeaEnd){s=surface(mat==SeaPile?Timber:mat==SeaWet?Granite:Quarry,p,n,px,id,Weather{});watermarks::mark(s.colour,s.rough,p.x+p.z,p.y,coast::Coats::it().water,px);return o;}      // field stones of walls at the sea, dressed or rough, and piles: p.y is the height over the mean sea
    if(mat==SeaCable){const double ring=p.y/24,k=keep(24,px),e=std::abs(ring-std::floor(ring)-.5)*2;s.colour=P{.20,.205,.21}*(1+.35*k*(soft((e-.8)*8)-.17)+.25*grain(p.x+p.z,p.y,60,5,px,3));s.metal=.55;s.rough=.45;return o;}
    if(mat==SeaWeed||mat==SeaSalt){                              // the tide's marks on stone: weed in clumps with bare stone between, salt as a thin dry bloom that ends nowhere sharply
        const double a=std::abs(n.y)>.7?p.x:p.x+p.z,b=std::abs(n.y)>.7?p.z:p.y;const P stone=P{.21,.20,.18}*(1+.5*grain(a,b,3,6,px,id));
        if(mat==SeaWeed){const double c=soft((noise(a/.55,b/.8,id+3)+.5*(noise(a/.13,b/.16,id+9)-.5)-.40)*5),k=keep(.5,px);if(bare()){s.colour=stone*(.62-.27*(c*k+.6*(1-k)));s.rough=.34;return o;}s.colour=lerp(stone*.7,lerp({.030,.040,.014},{.075,.070,.022},noise(a/.09,b/.3,id+4)),c*k+.6*(1-k));s.rough=.38;return o;}
        const double c=soft((noise(a/.9,b/.5,id+5)-.52)*5),k=keep(.6,px);s.colour=lerp(stone,{.42,.41,.38},.55*(c*k+.4*(1-k)));s.rough=.93;return o;}
    if(mat==SeaHard){                                            // stone setts running into the sea: p.y is the height over still water. Weed, then wet, then a faint bloom of salt; every border wanders
        const bool patch=noise(p.x/5.3,p.z/4.1,id+21)>.71;const double sway=.10*(noise(p.x/2.7,p.z/2.1,id+22)-.5)+.03*(noise(p.x/.5,p.z/.6,id+23)-.5);const int row=int(std::floor((p.z+sway)/.34));const double wide=patch?.19:.42+.46*rnd(row,31,id),deep=patch?.17:.34,gap=patch?.022:.018+.035*noise(p.x/1.9,p.z/1.4,id+24);
        const Tile t=tiles(p.x+sway,p.z+sway,wide,deep,patch?.5:rnd(row,32,id));const double j=joint(t,gap,px,wide,deep),k=keep(deep,px),each=(rnd(t.i,t.j,id+9)-.5)*k,h=p.y+.55*(noise(p.x/3.1,p.z/2.3,id+3)-.5)+.25*(noise(p.x/.7,p.z/.6,id+4)-.5)+.12*each;
        P c=P{.235,.228,.21}*(1+.52*each+.35*grain(p.x,p.z,5,6,px,id));if(patch)c=c*P{.86,.84,.88}.x;
        const double low=soft((noise(p.x/4.7,p.z/3.6,id+25)-.63)*7),gone=k*(rnd(t.i,t.j,id+26)<(h<1.1?.17:.03)+.10*low?1:0)*(1-j);      // low: where the bed has sunk; gone: a stone is missing, sand and grit lie in the hole
        c=lerp(c,P{.155,.135,.10}*(1+.5*grain(p.x,p.z,30,6,px,id+27)),std::max(.62*j,.9*gone));const double salt=soft((h-.95)*3)*(1-soft((h-1.9)*2)),wet=1-soft((h-1.05)*2.4),weed=(1-soft((h-.42)*3))*soft((noise(p.x/.8,p.z/1.1,id+6)-.30)*5);
        c=lerp(c,{.40,.39,.365},.30*salt*soft((noise(p.x/1.3,p.z/.9,id+7)-.42)*5));c=c*(1-.55*wet);if(bare()){const double tide=1-soft((h-.34)*4);c=c*(1-.30*weed)*(1-.58*tide);}else c=lerp(c,lerp({.028,.040,.014},{.070,.072,.022},noise(p.x/.12,p.z/.2,id+8)),.92*weed);{const double film=wet*soft((noise(p.x/1.7,p.z/1.1,id+9)-.62)*7);{const double line=h-.80-.16*(noise(p.x/2.2,p.z/2.2,id+28)-.5),wrack=soft(1-std::abs(line)/.11)*soft((noise(p.x/.35,p.z/.22,id+29)-.38)*5);c=lerp(c,{.040,.029,.017},.85*wrack);      // dead weed left by the last tide, and shells in it
            const double kf=keep(.05,px),shell=noise(p.x/.024,p.z/.019,id+30);if(h>.05&&h<1.)c=lerp(c,{.40,.36,.30},keep(.022,px)*soft((shell-.93)*40)*.75*soft((noise(p.x/.7,p.z/.45,id+31)-.62)*8));(void)kf;}
            const double pool=soft((low-.72)*9)*soft((h-.7)*3);s.colour=c*(1-.45*low)*(1-.35*pool);s.rough=(.88-.20*wet-.30*film)*(1-pool)+.30*pool;
            if(k>0&&pool<.5){const double a_=(rnd(t.i,t.j,id+33)-.5)*.13*k,b_=(rnd(t.i,t.j,id+34)-.5)*.13*k;s.normal=(n+P{a_,0,b_}).unit();}}return o;}      // damp stone is dark, not a mirror; only thin films of water in the hollows shine
    if(mat==SeaSett){            // small paving stones in bows, one stone to a field: grey basalt, warm sandstone, burnt clinker; worn pale where people walk, sand in the joints
        const double pick=rnd(int(id),61);const P base=pick<.40?P{.155,.150,.145}:pick<.75?P{.285,.235,.170}:P{.235,.120,.085};const bool turn=rnd(int(id),62)<.5;const double a0=turn?p.z:p.x,b0=turn?p.x:p.z,bow=.16*std::cos(a0*2.4)*keep(1.2,px);
        const Tile t=tiles(a0,b0+bow,.21,.115,.5);const double j=joint(t,.011,px,.21,.115),e=(rnd(t.i,t.j,id+9)-.5)*keep(.115,px),sunk=soft((noise(a0/2.9,b0/2.3,id+3)-.58)*6)*keep(2.5,px);
        P c=base*(1+.46*e+.22*grain(a0,b0,3,6,px,id+4)+.16*(noise(a0/3.7,b0/1.9,id+5)-.5)*keep(2,px));{const double step=pick<.5?1.9:2.85,fa=a0/step-std::floor(a0/step),fb=b0/step-std::floor(b0/step),kb=keep(.23,px),line=std::max(fa*step<.23?1.:0.,fb*step<.23?1.:0.),mean=1-(1-.23/step)*(1-.23/step);const bool odd=(int(std::floor(a0/step))+int(std::floor(b0/step)))&1;c=c*(1+(odd?.16:-.13)*keep(step,px));c=lerp(c,P{.335,.310,.265}*(1+.3*e),.8*(line*kb+mean*(1-kb)));}
        c=lerp(c,{.215,.190,.150},.55*j);c=c*(1-.22*sunk);s.colour=c;s.rough=.84;return o;}
    if(mat==SeaFlag){            // flagstones in courses of unequal width; three quarries by stretch, single stones replaced, a trodden way that wanders, dirt where nobody walks, dark spills
        const double a=p.x,b=p.z,sway=2.6*(noise(a/19,3.1,id+41)-.5);const int row=int(std::floor(b/.74));const double wide=.72+.95*rnd(row,71,id),kf=keep(.74,px),kb=keep(5,px);const Tile t=tiles(a+3.7*rnd(row,72,id),b,wide,.74,0);const double j=joint(t,.012+.012*noise(a/2.3,b/1.7,id+42),px,wide,.74),e=rnd(t.i,t.j,id+9);
        const double field=rnd(int(std::floor((a+2.2*(noise(b/3,1.7,id+43)-.5))/11.8)),int(std::floor(b/9.4)),id+44);P c=field<.40?P{.300,.278,.240}:field<.72?P{.232,.222,.208}:P{.275,.232,.182};const P odd=rnd(t.i,t.j,id+45)<.5?P{.165,.160,.158}:P{.345,.320,.275};
        c=lerp(c,odd,(rnd(t.i,t.j,id+46)<.07?.8:0)*kf);c=c*(1+.34*(e-.5)*kf+.24*grain(a,b,3,6,px,id+47));
        const double way=soft((noise(a/23,(b+sway)/3.1,id+48)-.50)*5)*kb,dirt=soft((noise(a/4.3,b/2.9,id+49)-.52)*5)*(1-way)*kb,spill=soft((noise(a/1.3,b/1.1,id+50)-.74)*12)*keep(1.2,px);
        c=c*(1+.17*way-.30*dirt-.33*spill);c=lerp(c,P{.120,.104,.082},(.72-.25*way)*j);s.colour=c;s.rough=.86-.16*way-.10*spill;
        if(kf>0){const double q=.030*kf;s.normal=(n+P{(rnd(t.i,t.j,id+51)-.5)*q,0,(rnd(t.i,t.j,id+52)-.5)*q}).unit();}return o;}
    if(mat==SeaPool){const double r_=grain(p.x,p.z,3,2,px,id);s.colour=P{.016,.030,.030}*(1+.3*r_);s.rough=.05;return o;}      // a basin: dark, still water
    const bool crop_=mat>=SeaCrop&&mat<SeaCropEnd;if((mat==SeaGarden||crop_)&&bare()){      // a place for plants, still bare: earth and gravel
        const double g=grain(p.x,p.z,45,8,px,id);s.colour=lerp({.125,.098,.070},{.215,.180,.132},std::clamp(.5+1.6*g,0.,1.));const double damp=soft((noise(p.x/9,p.z/12,id+12)-.60)*6);s.colour=s.colour*(1-.32*damp);
        {const double c=noise(p.x/.21,p.z/.19,id+14),kf=keep(.25,px);s.colour=s.colour*(1+.30*(c-.5)*kf);}
        s.colour=s.colour*.72;
        {const int kind=crop_?mat-SeaCrop:3;const bool turn=kind==1||kind==4;const double a=turn?p.z:p.x,b=turn?p.x:p.z,pitch=kind==5?1.15:kind==0?.62:.78,w=6.2831853*(b+.22*(noise(a/3.7,b/2.3,id+16)-.5)+.05*(noise(a/.5,b/.4,id+20)-.5))/pitch,k=keep(pitch,px),rows=0.;      // the rows are mounds now (sea.hpp, rows_)
            
            const double dug=rows*(.15+.85*soft((noise(a/5.5,b/3.1,id+17)-.40)*5)),straw=soft((noise(a/3.1,b/2.4,id+18)-(kind==4?.22:kind==2?.42:.68))*6);
            if(kind==5)s.colour=s.colour*.70;if(kind==2)s.colour=lerp(s.colour,P{.175,.140,.095},.55);
            s.colour=s.colour*(1+.26*std::cos(w)*k*dug);const double blade=noise(a/.09,b/.021,id+19);s.colour=lerp(s.colour,P{.225,.178,.102}*(1+.5*(blade-.5)*keep(.05,px)),.62*straw*(.6+.4*std::cos(w)*k*rows));
            const double lump=noise(a/.47,b/.41,id+21),kl=keep(.45,px);if(kind==3)s.colour=s.colour*(1+.55*(lump-.5)*kl);
            if(k>0||kl>0){const double tilt=.34*std::sin(w)*k*dug,tx=(kind==3?.18:.16)*(noise(a/.47+3,b/.41,id+22)-.5)*kl,tz=(kind==3?.18:.16)*(noise(a/.47,b/.41+3,id+23)-.5)*kl;s.normal=(n+(turn?P{tilt+tx,0,tz}:P{tx,0,tilt+tz})).unit();}}
        s.rough=.95;{static const bool finest=[]{const char* e=std::getenv("PERI_CIV_FINE");return !e||*e!='0';}();if(finest&&px<.06){static constexpr double rock[3]={.258,.255,.238};const peri_fine::Fine f=peri_fine::ground(peri_fine::Kind::Soil,p.x,p.z,px,7,rock,1);peri_fine::paint(f,s.colour.x,s.colour.y,s.colour.z,s.rough);s.normal=(s.normal-P{f.da,0,f.db}).unit();}}      // rock: the granite of kerbs and walls here (skin.hpp)
        return o;}      // watered earth, about 7 % bright (rule of a2fbc4b28f64448a3); ways through parks are built, not painted
    if(mat==SeaGarden||crop_){
        const double g=grain(p.x,p.z,45,8,px,id);s.colour=lerp({.055,.085,.028},{.115,.125,.050},std::clamp(.5+1.6*g,0.,1.));const double dry=soft((noise(p.x/17,p.z/21,id+11)-.45)*4),damp=soft((noise(p.x/9,p.z/12,id+12)-.60)*6);s.colour=lerp(s.colour,{.205,.185,.085},.55*dry);s.colour=lerp(s.colour,{.040,.070,.030},.6*damp);      // dry grass, damp hollows
        {const double c=noise(p.x/5,p.z/5,id+13),dot=noise(p.x/.16,p.z/.16,id+14),kf=keep(.2,px);s.colour=lerp(s.colour,noise(p.x/11,p.z/11,id+15)<.5?P{.50,.42,.10}:P{.42,.20,.34},soft((c-.55)*8)*(kf*soft((dot-.72)*14)*.8+(1-kf)*.05));}      // flowers in drifts
        const double path=std::abs(noise(p.x/38,p.z/38,id+5)-.5),k=keep(5,px);s.colour=lerp(s.colour,P{.33,.28,.20}*(1+.4*grain(p.x,p.z,.4,3,px,id+2)),k*(1-soft((path-.022)/.012))+(1-k)*.06);s.rough=.95;return o;}
    if(mat==SeaCrown){                                           // leaves in lumps: every crown its own green, dark hollows between the clusters, sun-bleached tips
        const double hue=rnd(int(id),41),u=p.x+.43*p.y,v=p.z-.37*p.y,k=keep(.5,px),kf=keep(.12,px);P c=hue<.45?P{.052,.088,.026}:hue<.75?P{.078,.112,.034}:hue<.90?P{.098,.122,.070}:P{.040,.072,.034};
        const double lump=noise(u/.55,v/.55,id+3),leaf=noise(u/.11,v/.13,id+4);c=c*(1+.20*(rnd(int(id),43)-.5)+k*1.1*(lump-.5)+kf*.9*(leaf-.5));c=lerp(c,{.135,.135,.050},.35*soft((leaf-.62)*8)*kf+.05*(1-kf));c=c*(.62+.38*soft(n.y*.8+.6));
        const P tilt{(noise(u/.30+7,v/.30,id+5)-.5)*1.5*k,(noise(u/.30,v/.30+9,id+6)-.5)*1.1*k,(noise(u/.30+3,v/.30+5,id+7)-.5)*1.5*k};s.normal=(n+tilt).unit();s.colour=c;s.rough=.72;return o;}
    if(mat>=SeaTone){                                            // cut or plastered wall in the district's stone; paving in setts
        const int i=mat>=SeaSlate?5*Tones+mat-SeaSlate:mat-SeaTone,role=i%5,set=i/5;const bool level=std::abs(n.y)>.72,alongX=std::abs(n.z)>std::abs(n.x);const double a=level?p.x:alongX?p.x:p.z,b=level?p.z:p.y;const unsigned way=id*8u+unsigned(level?5:alongX?(n.z>0):2+(n.x>0));
        P c=toneOf(i)*(1+.20*(rnd(int(id),31)-.5));
        if(n.y>.72&&role<3){static const P roof[7]={{.30,.165,.105},{.40,.37,.32},{.165,.27,.235},{.32,.155,.10},{.17,.185,.21},{.135,.18,.25},{.285,.295,.315}};const int other_=rnd(int(id),51)<.20?1+int(rnd(int(id),52)*4.99):0;c=roof[set<6?(set+other_)%6:other_?other_:6]*(1+.14*(rnd(int(id),53)-.5));}
        if(role==4){const Tile t=tiles(a,b,1.2,.8,.5);const double j=joint(t,.02,px,1.2,.8),e=(rnd(t.i,t.j,id+9)-.5)*keep(.8,px);c=c*(1+.22*e+.30*grain(a,b,14,7,px,id+3)-.35*j);const Tile f=tiles(a,b,9,9,0);c=c*(1-.20*joint(f,.22,px,9,9));s.colour=c;s.rough=.88;return o;}
        const bool cut=role==3||set==4||role==1;const double W=cut?1.3:3.4,H=cut?.56:3.3;const Tile t=tiles(a+rnd(int(id),1)*7,b,W,H,cut?.5:0);const double j=joint(t,cut?.014:.02,px,W,H),e=(rnd(t.i,t.j,id+9)-.5)*keep(H,px);
        c=c*(1+(cut?.24:.07)*e+.34*grain(a,b,9,7,px,way)+.14*grain(a,b,.8,5,px,way+3)-.38*j);
        if(!level){const double run=std::clamp(.30+1.4*grain(a*3.1,b*.30,11,7,px,way+7),0.,1.);c={c.x*(1-.26*run),c.y*(1-.27*run),c.z*(1-.30*run)};}      // rain runs down
        else if(bare())c=c*(1-.18*soft((noise(a/3.7,b/3.1,id+5)-.56)*6)*keep(3,px)-.03*(1-keep(3,px)));
        else c=lerp(c,{.10,.115,.055},.30*soft((noise(a/3.7,b/3.1,id+5)-.56)*6)*keep(3,px)+.05*(1-keep(3,px)));
        s.rough=set==4?.62:.86;
        if(!level){const double fine=keep(.055,px),mid=keep(.35,px),big=keep(1.5,px);if(big>0){const P along=alongX?P{1,0,0}:P{0,0,1};double ta=0,tb=0;
            if(!cut){      // plaster: marks of the float, sand in it, mended fields, places where it has come off the stone, dirt running from the ends of the sills, fine cracks
                const double f1=noise(a/.43,b/.29,way+11),f2=mid>0?noise(a/.31+5,b/.37,way+12):.5;c=c*(1+.13*(f1-.5)*mid);ta+=.10*(f1-.5)*mid;tb+=.10*(f2-.5)*mid;
                const double mend=soft((noise(a/3.1,b/2.3,way+13)-.63)*16);c=lerp(c,{c.x*.84,c.y*.82,c.z*.77},mend*big);
                const double off=soft((noise(a/1.9,b/1.4,way+14)+.40*(noise(a/.31,b/.26,way+15)-.5)-.73-.17*soft((.78-noise(a/47,b/39,way+28)-.22*rnd(int(id),29))*7))*20);if(off>0){const Tile q=tiles(a,b,.58,.29,.5);const double e_=(rnd(q.i,q.j,way+16)-.5)*keep(.29,px),j_=joint(q,.022,px,.58,.29);const P bare_=toneOf(set*5+3)*(1+.5*e_+.3*grain(a,b,4,5,px,way+17)-.42*j_);c=lerp(c,bare_,.9*off*big);const double rim=off*(1-off)*4;c=c*(1-.30*rim*mid);ta*=1-off;ta+=off*.12*e_;}
                const double v=(b+1.2)/4.2,floor_=std::floor(v),y=(v-floor_)*4.2,drop=std::fmod(.95-y+4.2,4.2),bay=std::floor((a+112)/12),in=a+112-12*bay,mid_=in<6?3.5:8.5,end=std::abs(std::abs(in-mid_)-.90);const int which=int(bay)*2+(in>=6);const int row=int(floor_)-(y>.95?0:1);
                const double len=.5+2.6*rnd(which,row,way+18),run=soft(1.15-end/.17)*soft((1-drop/len)*1.6)*(.45+.55*noise(a/.045,b/1.9,way+19));c={c.x*(1-.40*run*mid),c.y*(1-.42*run*mid),c.z*(1-.46*run*mid)};
                const double thin=keep(.03,px);if(thin>0){const double w_=std::abs(noise(a/1.7,b/2.6,way+20)+.18*(noise(a/.19,b/.23,way+21)-.5)-.5);c=c*(1-.45*thin*soft(1-w_/.0045)*soft((noise(a/5.1,b/4.3,way+22)-.50)*8));}
            }else{const double e2=rnd(t.i,t.j,way+23)-.5,e3=rnd(t.i,t.j,way+24)-.5,kt=keep(.56,px);ta+=.09*e2*kt;tb+=.09*e3*kt;c=c*(1+.20*(noise(a/.21,b/.17,way+25)-.5)*keep(.2,px));}
            if(fine>0){const double g1=noise(a/.047,b/.043,way+26)-.5,g2=noise(a/.041+9,b/.052,way+27)-.5;c=c*(1+.20*g1*fine);ta+=.26*g1*fine;tb+=.26*g2*fine;}
            s.normal=(n+along*ta+P{0,tb,0}).unit();}}
        s.colour=c;return o;}
    if(mat==SeaDeck||std::abs(n.y)>.72){
        // A deck or a roof: paving in fields, repairs, water stains, some planting; lamps on posts every 24 m on decks.
        const bool deck=mat==SeaDeck;const P base=deck?P{.27,.25,.22}:lerp(wallOf(mat),{.30,.29,.27},.5);const double a=p.x,b=p.z;
        const Tile t=tiles(a,b,deck?9:6,deck?6:4,.5);const double j=joint(t,.12,px,deck?9:6,deck?6:4),e=(rnd(t.i,t.j,id)-.5)*keep(5,px);s.colour=base*(1+.28*e+.5*grain(a,b,28,8,px,id+3)-.35*j);if(deck){const double streak=.6*noise(a/260,b/5.5,7171)+.4*noise(a/90,b/1.9,7172);s.colour=s.colour*(1-.42*soft((streak-.50)*5)*keep(6,px)-.10*(1-keep(6,px)));}
        const double f=noise(a/31+3,b/31,id+7),green=soft((f-(deck?.70:.60))*12),kg=keep(20,px);if(!bare())s.colour=lerp(s.colour,{.085,.105,.045},deck?0:(green*kg+(1-kg)*.24)*.9);
        return o;}
    // A wall. Along: the level direction that fits the wall best; storeys are level in the world, however the wall leans.
    const int k=mat-Sea0;const bool alongX=std::abs(n.z)>std::abs(n.x);const double a=alongX?p.x:p.z,b=p.y;const unsigned way=id*8u+unsigned(alongX?(n.z>0):2+(n.x>0));
    // Cast in lifts of 6 m and bays of 22 m, ribs between the bays, patched and stained; stains run down.
    const P wall=wallOf(k)*(1+.22*(rnd(int(id),21)-.5));const double W=22,H=6;const Tile z=tiles(a,b,W,H,.5);const double kz=keep(H,px);
    const P stain=lerp({1,1,1},{.62,.58,.52},std::clamp(.35+1.3*grain(a*2.2,b*.35,34,7,px,way),0.,1.));P c=wall*(1+.45*grain(a,b,60,9,px,way+11)+.16*(rnd(z.j,z.i,way+5)-.5)*kz);c={c.x*stain.x,c.y*stain.y,c.z*stain.z};
    s.colour=c*(1-.4*joint(z,.25,px,W,H));(void)night;return o;
}
}
