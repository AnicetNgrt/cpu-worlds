#pragma once
// Colours of the harbour towns: every house takes its own from the common function (civ/colour/building.hpp, a2c83), by rock, wood, climate, wealth and people.
// Worked out once per town into small tables, so a pixel only reads a number. The town is told by its shore record (Maker).
#include "colours.hpp"
#include "water-marks.hpp"
namespace civ::coast {
enum Skin {SkThatch,SkShingle,SkTile,SkMetal,SkBoard,SkPlaster,SkTrim,SkDeck,SkEarth,Skins};
struct Coats {
    static constexpr int N=128;building_::Site site;building_::C tab[Skins][N];double rough[Skins];building_::C deck;watermarks::Water water;      // water: what the sea leaves on stone; deck: the mean of all planks, what a plank becomes with distance
    static Coats& it(){static Coats c;return c;}
    Coats(){site.on=true;fill();}
    void set(const building_::Site& s){site=s;fill();}
    void fill(){
        using namespace building_;const int kindOf[4]={3,2,1,5};      // what the common roof calls reed, shingle, tile and sheet
        for(int m=0;m<Skins;++m){rough[m]=m==SkMetal?.5:m==SkBoard||m==SkTrim?.72:.93;for(int i=0;i<N;++i){const unsigned h=unsigned(i)*2654435761u+7;
            if(m<=SkMetal){building_::Site s=site;building_::Coat c;bool got=false;for(int q=0;q<240&&!got;++q){if(q&&q%40==0)s.culture+=101;c=coat(s,building_::Roof,h+unsigned(q)*7919u);got=c.kind==kindOf[m];}
                const double old=luck(h,83);if(m==SkThatch){const double a=1-(1-old)*(1-old),moss=std::max(0.,luck(h,97)-.62)*1.5*old;tab[m][i]=varied(mix(a<.5?mix(C{.47,.35,.17},C{.34,.285,.20},2*a):mix(C{.34,.285,.20},C{.19,.175,.145},2*a-1),C{.13,.155,.065},moss),h,h,.24);continue;}      // roofs are renewed one by one: new gold beside old grey
                if(got){tab[m][i]=c.c;continue;}      // the climate would not choose this roof, but the maker needs its colour (a shed, a tent roof)
                const C own=m==SkThatch?mix(C{.46,.35,.18},C{.27,.245,.20},old):m==SkShingle?mix(timber(site.wood).fresh,timber(site.wood).grey,.35+.6*old):m==SkTile?mix(C{.420,.175,.095},C{.480,.330,.200},old*.7):mix(C{.36,.36,.34},C{.27,.31,.33},old);tab[m][i]=varied(own,h,h,.18);}
            else if(m==SkDeck){const C q=varied(mix(timber(site.wood).fresh,timber(site.wood).grey,luck(h,71)<.03?.35:.82+.18*luck(h,83)),h,h,.05);const double k=.50+.13*luck(h,89);tab[m][i]={q.x*k,q.y*k,q.z*k};}      // walked on, wet, salted: grey, darker than a wall; now and then a new plank
            else if(m==SkEarth)tab[m][i]=soilOf(site);      // yards and paths worn bare
            else if(m==SkBoard)tab[m][i]=luck(h,3)<.22?coat(site,building_::Frame,h).c:coat(site,building_::Door,h).c;
            else tab[m][i]=coat(site,m==SkPlaster?int(building_::Plastered):int(building_::Door),m==SkTrim?h*3u+5u:h).c;}}
        // Lime and paint out of doors: the palest coat gives back two thirds of the light, not more; paler ones burn out in the sun
        for(int m:{int(SkBoard),int(SkPlaster),int(SkTrim)})for(int i=0;i<N;++i){building_::C& q=tab[m][i];const double k=std::min(1.,.62/std::max(1e-6,double(std::max(q.x,std::max(q.y,q.z)))));q={q.x*k,q.y*k,q.z*k};}
        deck={0,0,0};for(int i=0;i<N;++i){deck.x+=tab[SkDeck][i].x/N;deck.y+=tab[SkDeck][i].y/N;deck.z+=tab[SkDeck][i].z/N;}}
    building_::C of(int m,unsigned house)const{return tab[m][(house*2654435761u>>13)%N];}
};
}
