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
namespace civcity::people {
using Maker=std::shared_ptr<const Form>(*)(unsigned,double);
template<int K> std::shared_ptr<const Form> one(unsigned seed,double t){static const char* const name[49]={"stander","speaker","worker","seller","bencher","pilot","sweeper","talker","listener","climber","leaner","walker","reader","diner","cook","elder","hamper","bun","counter:0","counter:1","counter:2","pair:0","pair:1","circle:2:0","circle:2:1","circle:3:0","circle:3:1","circle:3:2","circle:4:0","circle:4:1","circle:4:2","circle:4:3","circle:5:0","circle:5:1","circle:5:2","circle:5:3","circle:5:4","suit","suitrail","suitcarry","bencher:44","bencher:45","bencher:46","bencher:47","bencher:48","bencher:49","bencher:50","bencher:51","bencher:52"};return civ::life::streetPerson(name[K],seed,t,place::run,place::rise,place::sill,place::deep);}
template<int K> std::shared_ptr<const Form> atTable(unsigned seed,double t){static const char name[9]={'d','i','n','e','r',':',char('0'+K/2),K%2?'r':'l',0};return civ::life::streetPerson(name,seed,t);}      // diner:0l to diner:8r, table.hpp
template<int... K> Maker tableMaker(int k,std::integer_sequence<int,K...>){static const Maker all[]={&atTable<K>...};return all[k];}
inline Maker maker(const std::string& n){if(n.size()==8&&n.compare(0,6,"diner:")==0&&n[6]>='0'&&n[6]<='8'&&(n[7]=='l'||n[7]=='r'))return tableMaker(2*(n[6]-'0')+(n[7]=='r'),std::make_integer_sequence<int,18>());return n=="stander"?&one<0>:n=="speaker"?&one<1>:n=="worker"?&one<2>:n=="seller"?&one<3>:n=="bencher"?&one<4>:n=="pilot"?&one<5>:n=="sweeper"?&one<6>:n=="talker"?&one<7>:n=="listener"?&one<8>:n=="climber"?&one<9>:n=="leaner"?&one<10>:n=="walker"?&one<11>:n=="reader"?&one<12>:n=="diner"?&one<13>:n=="cook"?&one<14>:n=="elder"?&one<15>:n=="hamper"?&one<16>:n=="bun"?&one<17>:n=="counter:0"?&one<18>:n=="counter:1"?&one<19>:n=="counter:2"?&one<20>:n=="pair:0"?&one<21>:n=="pair:1"?&one<22>:n=="circle:2:0"?&one<23>:n=="circle:2:1"?&one<24>:n=="circle:3:0"?&one<25>:n=="circle:3:1"?&one<26>:n=="circle:3:2"?&one<27>:n=="circle:4:0"?&one<28>:n=="circle:4:1"?&one<29>:n=="circle:4:2"?&one<30>:n=="circle:4:3"?&one<31>:n=="circle:5:0"?&one<32>:n=="circle:5:1"?&one<33>:n=="circle:5:2"?&one<34>:n=="circle:5:3"?&one<35>:n=="circle:5:4"?&one<36>:n=="suit"?&one<37>:n=="suitrail"?&one<38>:n=="suitcarry"?&one<39>:n=="bencher:44"?&one<40>:n=="bencher:45"?&one<41>:n=="bencher:46"?&one<42>:n=="bencher:47"?&one<43>:n=="bencher:48"?&one<44>:n=="bencher:49"?&one<45>:n=="bencher:50"?&one<46>:n=="bencher:51"?&one<47>:n=="bencher:52"?&one<48>:nullptr;}
// The file of a place's people. `form KIND x y z spin seed`: somebody who stays. `route N SPEED` and N lines `x y z`: a closed way; after it `walk SEED METRES`: somebody
// on it, that far along at time 0. add(make,x,y,z,spin,seed) for each. Answers what is wrong, or nothing.
inline std::shared_ptr<const Form> lap(unsigned n,double t){return civ::life::lapForm(n,t);}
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
        else if(k=="walk"){if(!way){note("somebody who walks without a route, left out");continue;}if(std::sscanf(line," %*s %lf %lf",q,q+1)!=2||!fine(q,2)||!(q[0]>=0&&q[0]<4294967296.)){note("a walk line that cannot be read, left out");continue;}
            auto& all=civ::life::laps();all.push_back({way,q[1],unsigned(q[0])});add(&lap,way->p[0][0],way->p[1][0],way->p[2][0],0.,unsigned(all.size()-1));}
        else note("unknown word "+k+", line left out");}
    std::fclose(h);for(const auto& f:fault)std::fprintf(stderr,"PERI_CIV people: FAULT in %s, first on line %d, %d times: %s\n",file,f.second.second,f.second.first,f.first.c_str());return {};}
}
