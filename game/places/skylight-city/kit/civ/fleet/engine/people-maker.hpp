#pragma once
// The people of civ/life/people as forms. In civ-forms.hpp: include this after civ-form.hpp, and in maker(): if(const auto m=people::maker(name))return m;
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <utility>
#include <vector>
#include <cstdio>
#include <memory>
#include <string>
#include "civ-form.hpp"
#include "people-form.hpp"
#include "people-place.hpp"
#include "people-later.hpp"
#include "days.hpp"
namespace civcity::people {
using Maker=std::shared_ptr<const Form>(*)(unsigned,double);
template<int K> const char* called(){static const char* const name[49]={"stander","speaker","worker","seller","bencher","pilot","sweeper","talker","listener","climber","leaner","walker","reader","diner","cook","elder","hamper","bun","counter:0","counter:1","counter:2","pair:0","pair:1","circle:2:0","circle:2:1","circle:3:0","circle:3:1","circle:3:2","circle:4:0","circle:4:1","circle:4:2","circle:4:3","circle:5:0","circle:5:1","circle:5:2","circle:5:3","circle:5:4","suit","suitrail","suitcarry","bencher:44","bencher:45","bencher:46","bencher:47","bencher:48","bencher:49","bencher:50","bencher:51","bencher:52"};return name[K];}
template<int K> std::shared_ptr<const Form> made(unsigned seed,double t){return civ::life::streetPerson(called<K>(),seed,t,place::run,place::rise,place::sill,place::deep);}
template<int K> std::shared_ptr<const Form> one(unsigned seed,double t){return later(called<K>(),&made<K>,seed,t);}
template<int K> std::shared_ptr<const Form> atTable(unsigned seed,double t){static const char name[9]={'d','i','n','e','r',':',char('0'+K/2),K%2?'r':'l',0};return civ::life::streetPerson(name,seed,t);}      // diner:0l to diner:8r, table.hpp
template<int... K> Maker tableMaker(int k,std::integer_sequence<int,K...>){static const Maker all[]={&atTable<K>...};return all[k];}
inline Maker maker(const std::string& n){if(n.size()==8&&n.compare(0,6,"diner:")==0&&n[6]>='0'&&n[6]<='8'&&(n[7]=='l'||n[7]=='r'))return tableMaker(2*(n[6]-'0')+(n[7]=='r'),std::make_integer_sequence<int,18>());return n=="stander"?&one<0>:n=="speaker"?&one<1>:n=="worker"?&one<2>:n=="seller"?&one<3>:n=="bencher"?&one<4>:n=="pilot"?&one<5>:n=="sweeper"?&one<6>:n=="talker"?&one<7>:n=="listener"?&one<8>:n=="climber"?&one<9>:n=="leaner"?&one<10>:n=="walker"?&one<11>:n=="reader"?&one<12>:n=="diner"?&one<13>:n=="cook"?&one<14>:n=="elder"?&one<15>:n=="hamper"?&one<16>:n=="bun"?&one<17>:n=="counter:0"?&one<18>:n=="counter:1"?&one<19>:n=="counter:2"?&one<20>:n=="pair:0"?&one<21>:n=="pair:1"?&one<22>:n=="circle:2:0"?&one<23>:n=="circle:2:1"?&one<24>:n=="circle:3:0"?&one<25>:n=="circle:3:1"?&one<26>:n=="circle:3:2"?&one<27>:n=="circle:4:0"?&one<28>:n=="circle:4:1"?&one<29>:n=="circle:4:2"?&one<30>:n=="circle:4:3"?&one<31>:n=="circle:5:0"?&one<32>:n=="circle:5:1"?&one<33>:n=="circle:5:2"?&one<34>:n=="circle:5:3"?&one<35>:n=="circle:5:4"?&one<36>:n=="suit"?&one<37>:n=="suitrail"?&one<38>:n=="suitcarry"?&one<39>:n=="bencher:44"?&one<40>:n=="bencher:45"?&one<41>:n=="bencher:46"?&one<42>:n=="bencher:47"?&one<43>:n=="bencher:48"?&one<44>:n=="bencher:49"?&one<45>:n=="bencher:50"?&one<46>:n=="bencher:51"?&one<47>:n=="bencher:52"?&one<48>:nullptr;}
// The file of a place's people. `form KIND x y z spin seed`: somebody who stays. `route N SPEED` and N lines `x y z`: a closed way; after it `walk SEED METRES`: somebody
// on it, that far along at time 0. `home diner:HS x y z spin seed LEAVE BACK SPEED N` and N lines `x y z`: somebody at a table who goes home at that local hour, by these
// points from beside the seat to behind an open door, and is back at the table at the other hour (home.hpp). add(make,x,y,z,spin,seed) for each. Answers what is wrong, or nothing.
inline std::shared_ptr<const Form> home(unsigned n,double t){return civ::life::homeForm(n,t);}
inline std::shared_ptr<const Form> lapMade(unsigned n,double t){return civ::life::lapForm(n,t);}
inline std::shared_ptr<const Form> lap(unsigned n,double t){return laterLap(&lapMade,n,t);}
// Who goes round with a pack or with something on the head (days.hpp): made when the first ray reaches the place on the way. Carts, beasts and the other loads as before.
inline std::shared_ptr<const Form> round(unsigned n,double t){namespace d=civ::life::days;const auto& l=d::rounds().at(n);if(t==0||(l.load!=d::Pack&&l.load!=d::Head))return d::roundForm(n,t);
    const civ::life::Circuit& r=*l.way;const auto o=r.at(r.lap(l.start+r.speed*std::fmod(t,r.length/r.speed)));const P m{o.x-r.p[0][0],o.y-r.p[1][0],o.z-r.p[2][0]};return std::allocate_shared<Later>(civ::life::Again<Later>(),&d::roundForm,n,t,m+P{-1.1,-.6,-1.1},m+P{1.1,2.9,1.1});}
// A fault in the list never takes the place away: the figure of an unknown kind is replaced (`bencher:77` by `bencher`, else somebody who stands), a line that cannot be
// read is left out, and the log says once per kind of fault what happened, how often, and on which line first. So the answer is always empty.
template<class Add> std::string read(const char* file,Add add){
    std::FILE* h=std::fopen(file,"r");if(!h){std::fprintf(stderr,"PERI_CIV people: FAULT, cannot open %s, the place has nobody from it\n",file);return {};}
    std::map<std::string,std::pair<int,int>> fault;int row=0;const auto note=[&](const std::string& what){auto& f=fault[what];if(!f.first++)f.second=row;};
    char line[512];const auto next=[&]{if(!std::fgets(line,sizeof line,h))return false;++row;if(!std::strchr(line,'\n'))for(int c;(c=std::fgetc(h))!=EOF&&c!='\n';){}return true;};
    const auto fine=[](const double* q,int n){for(int i=0;i<n;++i)if(!std::isfinite(q[i]))return false;return true;};
    char word[32],kind[32];double q[5];std::shared_ptr<const civ::life::Circuit> way;bool held=false;
    while(held||next()){held=false;if(std::sscanf(line," %31s",word)!=1)continue;const std::string k=word;
        if(k=="form"){if(std::sscanf(line," %*s %31s %lf %lf %lf %lf %lf",kind,q,q+1,q+2,q+3,q+4)!=6||!fine(q,5)||!(q[4]>=0&&q[4]<4294967296.)){note("a form line that cannot be read, left out");continue;}
            Maker m=maker(kind);if(!m){std::string base=kind;base=base.substr(0,base.find(':'));m=maker(base);if(!m){base="stander";m=maker(base);}note("no form is called "+std::string(kind)+", "+base+" stands in");}
            add(m,q[0],q[1],q[2],q[3],unsigned(q[4]));}
        else if(k=="route"){way.reset();int n=0;double v=0;const bool head=std::sscanf(line," %*s %d %lf",&n,&v)==2&&n>=8&&n<=20000&&v>.4&&v<2;std::vector<std::array<double,3>> p;
            while(next()){std::array<double,3> a;if(std::sscanf(line," %lf %lf %lf",&a[0],&a[1],&a[2])!=3||!fine(a.data(),3)){if(std::sscanf(line," %31s",word)!=1)continue;held=true;break;}if(p.size()<20000)p.push_back(a);if(head&&p.size()==size_t(n))break;}
            if(!head||p.size()!=size_t(n)){note("a route that cannot be read, left out with its walkers");continue;}way=std::make_shared<const civ::life::Circuit>(p,v);}
        else if(k=="home"){double e[3];int n=0;const bool head=std::sscanf(line," %*s %31s %lf %lf %lf %lf %lf %lf %lf %lf %d",kind,q,q+1,q+2,q+3,q+4,e,e+1,e+2,&n)==10&&fine(q,5)&&fine(e,3)&&n>=3&&n<=4000&&e[2]>.4&&e[2]<2&&e[0]>=0&&e[0]<24&&e[1]>=0&&e[1]<24&&q[4]>=0&&q[4]<4294967296.;
            const bool table=std::strlen(kind)==8&&!std::strncmp(kind,"diner:",6)&&kind[6]>='0'&&kind[6]<='8'&&kind[6]!='6'&&(kind[7]=='l'||kind[7]=='r');const std::string kin=kind;const int way_=!head?0:kin.compare(0,7,"bencher")==0&&(kin.size()==7||kin.size()==10)?int(civ::life::FromBench):kin=="speaker"?int(civ::life::FromTalk):kin=="hamper"?int(civ::life::WithBasket):0;std::vector<std::array<double,3>> p;const double co=std::cos(head?q[3]:0),si=std::sin(head?q[3]:0);
            while(next()){std::array<double,3> a;if(std::sscanf(line," %lf %lf %lf",&a[0],&a[1],&a[2])!=3||!fine(a.data(),3)){if(std::sscanf(line," %31s",word)!=1)continue;held=true;break;}if(head){const double x=a[0]-q[0],z=a[2]-q[2];p.push_back({x*co-z*si,a[1]-q[1],x*si+z*co});if(p.size()==size_t(n))break;}}
            if(!head||(!table&&!way_)||p.size()!=size_t(n)){note("a home line that cannot be read, left out");continue;}const unsigned seed=unsigned(q[4]);if(way_){auto& all=civ::life::homes();civ::life::Home h;h.how=way_;h.seed=seed;h.seat=civ::life::seatOf(kin);const civ::life::Who w=civ::life::leaver(h,0).p.w;civ::life::Home made(w,way_,false,seed,e[0],e[1],e[2],p);made.seat=h.seat;all.push_back(std::move(made));add(&home,q[0],q[1],q[2],q[3],unsigned(all.size()-1));continue;}const int how=kind[6]-'0';civ::life::Who w=civ::life::tabler(seed,civ::life::street(),how>6);if(how<7&&w.coat>0){w.coat=0;w.vest=true;}
            auto& all=civ::life::homes();all.emplace_back(w,how,kind[7]=='r',seed,e[0],e[1],e[2],p);add(&home,q[0],q[1],q[2],q[3],unsigned(all.size()-1));}
        else if(k=="walk"){if(!way){note("somebody who walks without a route, left out");continue;}if(std::sscanf(line," %*s %lf %lf",q,q+1)!=2||!fine(q,2)||!(q[0]>=0&&q[0]<4294967296.)){note("a walk line that cannot be read, left out");continue;}
            auto& all=civ::life::laps();all.push_back({way,q[1],unsigned(q[0])});add(&lap,way->p[0][0],way->p[1][0],way->p[2][0],0.,unsigned(all.size()-1));}
        else{std::string why;const auto points=[&](int n){std::vector<std::array<double,3>> p;while(int(p.size())<n&&next()){std::array<double,3> a;if(std::sscanf(line," %lf %lf %lf",&a[0],&a[1],&a[2])!=3||!fine(a.data(),3)){if(std::sscanf(line," %31s",word)!=1)continue;held=true;break;}p.push_back(a);}return p;};
            const std::string text=line;if(!civ::life::days::line(k,text.c_str(),way,points,[&](Maker m,double x,double y,double z,double spin,unsigned seed){add(m==&civ::life::days::roundForm?&round:m,x,y,z,spin,seed);},why))note(why);}}      // what people do by the hour: days.hpp
    std::fclose(h);for(const auto& f:fault)std::fprintf(stderr,"PERI_CIV people: FAULT in %s, first on line %d, %d times: %s\n",file,f.second.second,f.second.first,f.first.c_str());return {};}
}
