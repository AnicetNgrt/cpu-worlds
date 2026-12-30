#pragma once
// The people of civ/life/people as forms. In civ-forms.hpp: include this after civ-form.hpp, and in maker(): if(const auto m=people::maker(name))return m;
#include <cstdio>
#include <memory>
#include <string>
#include "civ-form.hpp"
#include "people-form.hpp"
#include "people-place.hpp"
namespace civcity::people {
using Maker=std::shared_ptr<const Form>(*)(unsigned,double);
template<int K> std::shared_ptr<const Form> one(unsigned seed,double t){static const char* const name[40]={"stander","speaker","worker","seller","bencher","pilot","sweeper","talker","listener","climber","leaner","walker","reader","diner","cook","elder","hamper","bun","counter:0","counter:1","counter:2","pair:0","pair:1","circle:2:0","circle:2:1","circle:3:0","circle:3:1","circle:3:2","circle:4:0","circle:4:1","circle:4:2","circle:4:3","circle:5:0","circle:5:1","circle:5:2","circle:5:3","circle:5:4","hauler","baler","mender"};return civ::life::streetPerson(name[K],seed,t,place::run,place::rise,place::sill,place::deep);}
inline Maker maker(const std::string& n){return n=="stander"?&one<0>:n=="speaker"?&one<1>:n=="worker"?&one<2>:n=="seller"?&one<3>:n=="bencher"?&one<4>:n=="pilot"?&one<5>:n=="sweeper"?&one<6>:n=="talker"?&one<7>:n=="listener"?&one<8>:n=="climber"?&one<9>:n=="leaner"?&one<10>:n=="walker"?&one<11>:n=="reader"?&one<12>:n=="diner"?&one<13>:n=="cook"?&one<14>:n=="elder"?&one<15>:n=="hamper"?&one<16>:n=="bun"?&one<17>:n=="counter:0"?&one<18>:n=="counter:1"?&one<19>:n=="counter:2"?&one<20>:n=="pair:0"?&one<21>:n=="pair:1"?&one<22>:n=="circle:2:0"?&one<23>:n=="circle:2:1"?&one<24>:n=="circle:3:0"?&one<25>:n=="circle:3:1"?&one<26>:n=="circle:3:2"?&one<27>:n=="circle:4:0"?&one<28>:n=="circle:4:1"?&one<29>:n=="circle:4:2"?&one<30>:n=="circle:4:3"?&one<31>:n=="circle:5:0"?&one<32>:n=="circle:5:1"?&one<33>:n=="circle:5:2"?&one<34>:n=="circle:5:3"?&one<35>:n=="circle:5:4"?&one<36>:n=="hauler"?&one<37>:n=="baler"?&one<38>:n=="mender"?&one<39>:nullptr;}
// The file of a place's people. `form KIND x y z spin seed`: somebody who stays. `route N SPEED` and N lines `x y z`: a closed way; after it `walk SEED METRES`: somebody
// on it, that far along at time 0. add(make,x,y,z,spin,seed) for each. Answers what is wrong, or nothing.
inline std::shared_ptr<const Form> lap(unsigned n,double t){return civ::life::lapForm(n,t);}
template<class Add> std::string read(const char* file,Add add){
    std::FILE* h=std::fopen(file,"r");if(!h)return std::string("cannot open ")+file;std::string bad;char word[32],kind[32];double q[5];std::shared_ptr<const civ::life::Circuit> way;
    while(bad.empty()&&std::fscanf(h," %31s",word)==1){const std::string k=word;
        if(k=="form"){if(std::fscanf(h," %31s %lf %lf %lf %lf %lf",kind,q,q+1,q+2,q+3,q+4)!=6){bad="bad form line in ";break;}const Maker m=maker(kind);if(!m){bad=std::string("no form is called ")+kind+" in ";break;}add(m,q[0],q[1],q[2],q[3],unsigned(q[4]));}
        else if(k=="route"){int n;double v;if(std::fscanf(h," %d %lf",&n,&v)!=2||n<8||n>20000||!(v>.4&&v<2)){bad="bad route in ";break;}std::vector<std::array<double,3>> p(static_cast<size_t>(n));for(auto& a:p)if(std::fscanf(h," %lf %lf %lf",&a[0],&a[1],&a[2])!=3){bad="bad point of a route in ";break;}if(bad.empty())way=std::make_shared<const civ::life::Circuit>(p,v);}
        else if(k=="walk"){if(!way||std::fscanf(h," %lf %lf",q,q+1)!=2){bad="bad walk line in ";break;}auto& all=civ::life::laps();all.push_back({way,q[1],unsigned(q[0])});add(&lap,way->p[0][0],way->p[1][0],way->p[2][0],0.,unsigned(all.size()-1));}
        else bad="unknown word "+k+" in ";}
    std::fclose(h);return bad.empty()?bad:bad+file;}
}
