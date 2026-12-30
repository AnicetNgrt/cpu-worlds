#pragma once
// PERI_CIV_FARGLOW, close by. Included in civ-city.cpp before its first use; filled by lamp-weights.hpp.
// The lamps of one repeated part (a terrace, a tower, a quay) in its own axes, for the light they throw on it near by. No list of the town's millions is needed: a hit knows in which copy it lies.
static std::FILE* glowLog(){static std::FILE* f=[]{const char* n=std::getenv("PERI_CIV_FARGLOW_LOG");std::FILE* o=n?std::fopen(n,"a"):nullptr;if(o)std::setvbuf(o,nullptr,_IOLBF,4096);return o?o:stderr;}();return f;}
struct NearLamps {
    static constexpr double Reach=24;struct One {float x,y,z,r,power;int use;float ax=0,ay=0,az=0,thin=0;};      // thin>0: a long lamp, half its length along ax, ay, az, and its half width
         // r: ball round the body, power: mean disc in square metres
    struct Pane_ {float x,y,z,nx,ny,nz,area;};      // a window, middle of its outer face; the light it gives is that of the room behind it
    struct Set {std::vector<One> lamp;std::vector<std::pair<uint64_t,int>> cell;std::vector<Pane_> pane;std::vector<std::pair<uint64_t,int>> paneCell;};std::vector<Set> set;std::vector<char> awake;      // by part number
    static uint64_t key(int i,int j,int k){return uint64_t(unsigned(i+(1<<20)))<<42|uint64_t(unsigned(j+(1<<20)))<<21|uint64_t(unsigned(k+(1<<20)));}
    static int slot(double v){return int(std::floor(v/Reach));}
    void close(){for(Set& s:set){s.lamp.shrink_to_fit();s.cell.reserve(s.lamp.size());for(size_t i=0;i<s.lamp.size();++i){const One& l=s.lamp[i];s.cell.push_back({key(slot(l.x),slot(l.y),slot(l.z)),int(i)});}std::sort(s.cell.begin(),s.cell.end());s.pane.shrink_to_fit();s.paneCell.reserve(s.pane.size());for(size_t i=0;i<s.pane.size();++i){const Pane_& l=s.pane[i];s.paneCell.push_back({paneKey(l.x,l.y,l.z),int(i)});}std::sort(s.paneCell.begin(),s.paneCell.end());}}
    static constexpr double PaneReach=9;static uint64_t paneKey(double x,double y,double z){const auto q=[](double v){return int(std::floor(v/PaneReach));};return key(q(x),q(y),q(z));}
    template<class Do>void panes(int part,P at,const Do& go)const{const Set& s=set[size_t(part)];if(s.pane.empty())return;for(int i=-1;i<2;++i)for(int j=-1;j<2;++j)for(int k=-1;k<2;++k){const uint64_t q=paneKey(at.x+i*PaneReach,at.y+j*PaneReach,at.z+k*PaneReach);for(auto e=std::lower_bound(s.paneCell.begin(),s.paneCell.end(),std::make_pair(q,-1));e!=s.paneCell.end()&&e->first==q;++e)go(s.pane[size_t(e->second)]);}}
    size_t bytes()const{size_t n=set.capacity()*sizeof(Set);for(const Set& s:set)n+=s.lamp.capacity()*sizeof(One)+s.cell.capacity()*sizeof(s.cell[0])+s.pane.capacity()*sizeof(Pane_)+s.paneCell.capacity()*sizeof(s.cell[0]);return n;}
    size_t paneCount()const{size_t n=0;for(const Set& s:set)n+=s.pane.size();return n;}
    template<class Do>void round(int part,P at,const Do& go)const{const Set& s=set[size_t(part)];if(s.lamp.empty())return;for(int i=-1;i<2;++i)for(int j=-1;j<2;++j)for(int k=-1;k<2;++k){const uint64_t q=key(slot(at.x)+i,slot(at.y)+j,slot(at.z)+k);for(auto e=std::lower_bound(s.cell.begin(),s.cell.end(),std::make_pair(q,-1));e!=s.cell.end()&&e->first==q;++e)go(e->second,s.lamp[size_t(e->second)]);}}
    // PERI_CIV_LAMPHOOD (1, the default): how much of a body under its hood a point sees, by the hood's shape instead of one ray to the middle: the light fades over metres, as it does in reality, and costs no ray.
    // Houses2::hood: body .85 r, r, .85 r; the rim 1.94 r wide and .35 r below the middle. e: from the point to the lamp, far its length.
    static bool hoods(){static const bool on=[]{const char* h=std::getenv("PERI_CIV_LAMPHOOD"),*b=std::getenv("PERI_CIV_LAMPBESIDE"),*p=std::getenv("PERI_CIV_LAMPPROOF");return !(h&&*h=='0')&&(!b||*b=='3')&&(!p||*p=='0');}();return on;}
    static constexpr double hoodOut=2.4;                               // times r: the ray for all other shadows ends outside the hood
    static double stop(const One& l,double far){return l.thin<0&&hoods()&&far>hoodOut*l.r?hoodOut:1.05;}      // points on and in the hood itself: one ray to the body, as before
    static double underHood(const One& l,P e,double far){if(!(far>hoodOut*l.r))return 1;const double down=std::clamp((e.x*l.ax+e.y*l.ay+e.z*l.az)/far,-1.,1.),flat=std::sqrt(1-down*down),s=std::clamp((1.94*down-.35*flat)/std::sqrt(flat*flat+.7225*down*down),-1.,1.);return .5+(s*std::sqrt(1-s*s)+std::asin(s))/M_PI;}
    // One lamp in nine is out, more in some copies than in others: the share that burns in this copy, and whether this lamp does.
    static bool out(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_LAMPSOUT");return e&&*e=='1';}();return on;}      // 1: some lamps are broken by chance, and one piece in six is dark. The chance hangs on the order of the pieces: whatever is added to the town moves it, and lamps players know go out
    double share(unsigned copy,int part)const{return !out()?1:!awake[size_t(part)]&&skin::rnd(int(copy),8,46)<.16?.08:.66+.34*std::sqrt(skin::rnd(int(copy),7,46));}static inline const double meanShare=out()?.16*.08+.84*(.66+.34*2/3.):1;      // one piece in six is switched off for the night but for a lamp here and there
    bool burns(unsigned copy,int lamp,int part)const{return !out()||skin::rnd(int(copy),lamp,47)<share(copy,part);}      // awake: a piece with lamps along its ways (Solid::s[6]=1) stays lit all night
};
