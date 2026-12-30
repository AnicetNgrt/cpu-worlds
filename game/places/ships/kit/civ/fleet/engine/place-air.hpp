#pragma once
// PLACE AIR. How warm it is where a place stands, from the game's own climate map, so that nobody has to write it down for each place.
// Mean of the year at the water: the curve in the map's header (PERI_BIOSPHERE, 17 values over sin^2 of the latitude to the axis the climate turns about), as civ/history/climate-729.py reads it; .00553 degrees less for each metre up, as there.
// The map knows no season and no hour. The season comes from the sun: how much light a day brings now against the mean of the year, 45 degrees for a whole sun's worth (OURS, set for a mild coast, not from the map).
// The day of the year is fixed at the game's time 20300 and does not run on: nobody may change clothes in view, and five players must see what one sees. A year is about 840,000 s of game time.
// Other bodies and heights above 12 km have no map: people are indoors there, a heated hall of 20 degrees, and the log says so. PEOPLE_AIR=<degrees> in a place's settings wins over all of this.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
namespace civ::life {
struct PlaceAir {
    static constexpr double AXIS[3]={.4300017810761546,-.793849441986747,-.4300017810761546},Year=840000,Day=20300;
    // Light of a whole day on level ground, in suns; latitude and the sun's height over the climate's equator in radians.
    static double light(double la,double sun){const double c=std::clamp(-std::tan(la)*std::tan(sun),-1.,1.),h=std::acos(c);return (h*std::sin(la)*std::sin(sun)+std::cos(la)*std::cos(sun)*std::sin(h))/M_PI;}
    static double sunAt(double t){return -.7208*std::cos(2*M_PI*t/Year);}      // 41.3 degrees each way; the ephemeris says -40.6 at 20300
    static double season(double la){la=std::clamp(la,-1.55,1.55);double mean=0;for(int i=0;i<24;++i)mean+=light(la,sunAt((i+.5)*Year/24))/24;return 45*(light(la,sunAt(Day))-mean);}
    // Heights of the people (or whatever forms stand there) in a place or people file; without any, of the paths.
    static void stands(const char* name,std::vector<std::array<double,3>>& at,std::vector<std::array<double,3>>& ways,double (*o)[4],double (*a)[9]){std::FILE* f=name?std::fopen(name,"r"):nullptr;if(!f)return;char line[1024];
        while(std::fgets(line,sizeof line,f)){double v[9];char kind[64];
            if(o&&std::sscanf(line," origin %lf %lf %lf %lf",v,v+1,v+2,v+3)==4)for(int i=0;i<4;++i)(*o)[i]=v[i];
            else if(a&&std::sscanf(line," axes %lf %lf %lf %lf %lf %lf %lf %lf %lf",v,v+1,v+2,v+3,v+4,v+5,v+6,v+7,v+8)==9)for(int i=0;i<9;++i)(*a)[i]=v[i];
            else if(std::sscanf(line," form %63s %lf %lf %lf",kind,v,v+1,v+2)==4)at.push_back({v[0],v[1],v[2]});else if(std::sscanf(line," way %lf %lf %lf",v,v+1,v+2)==3)ways.push_back({v[0],v[1],v[2]});}
        std::fclose(f);}
    static float here(){
        if(const char* e=std::getenv("PEOPLE_AIR");e&&*e)return float(std::atof(e));
        const char* body=std::getenv("PERI_CIV_BODY");const char* why="it is not on Pelagos";float air=20;double la=0,high=0;
        if(!body||!*body||std::atoi(body)==0){
            double o[4]={0,0,0,0},a[9]={1,0,0,0,1,0,0,0,1};std::vector<std::array<double,3>> at,ways;stands(std::getenv("PERI_CIV_PLACE"),at,ways,&o,&a);if(const char* p=std::getenv("PERI_CIV_PEOPLE"))stands(p,at,ways,nullptr,nullptr);if(at.empty())at=ways;if(at.empty())at.push_back({0,0,0});
            std::vector<std::array<double,2>> all;for(const auto& p:at){double q[3],r=0,s=0;for(int i=0;i<3;++i){q[i]=o[i]+p[0]*a[i]+p[1]*a[3+i]+p[2]*a[6+i];r+=q[i]*q[i];}r=std::sqrt(r);if(r<1)continue;for(int i=0;i<3;++i)s+=q[i]/r*AXIS[i];all.push_back({r-1e7-o[3],s});}
            if(!all.empty()){std::sort(all.begin(),all.end());high=all[all.size()/2][0];const double s=all[all.size()/2][1];la=std::asin(std::clamp(s,-1.,1.));
                std::uint32_t w[31];const char* map=std::getenv("PERI_BIOSPHERE");std::FILE* f=map?std::fopen(map,"rb"):nullptr;const bool read=f&&std::fread(w,4,31,f)==31;if(f)std::fclose(f);
                if(high<-9000||high>12000)why="it is above the air";else if(!read)why="the climate map cannot be read";
                else{const double x=16*std::clamp(s*s,0.,1.);const int i=std::min(15,int(x));const double u=w[14+i]/1000.-64,v=w[15+i]/1000.-64;const double t=u+(x-i)*(v-u)-.00553*std::max(0.,high);
                    if(!(t>-90&&t<60))why="the climate map gives no sense";else{air=float(t+season(la));why=nullptr;std::fprintf(stderr,"PERI_CIV: people dressed for %.1f degrees (mean of the year %.1f, season %+.1f; latitude %.1f, %.0f m up)\n",double(air),t,season(la),la*57.29578,high);}}}
            else why="its place is not known";}
        if(why)std::fprintf(stderr,"PERI_CIV: people dressed for 20 degrees as in a heated hall, no climate map there: %s. PEOPLE_AIR=<degrees> says another\n",why);
        return air;}
};
}
