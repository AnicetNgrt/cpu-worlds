#pragma once
// The people of civ/life/people as forms. In civ-forms.hpp: include this after civ-form.hpp, and in maker(): if(const auto m=people::maker(name))return m;
#include <memory>
#include <string>
#include "civ-form.hpp"
#include "people-form.hpp"
#include "people-place.hpp"
namespace civcity::people {
using Maker=std::shared_ptr<const Form>(*)(unsigned,double);
template<int K> std::shared_ptr<const Form> one(unsigned seed,double t){static const char* const name[10]={"stander","speaker","worker","seller","bencher","pilot","sweeper","talker","listener","climber"};return civ::life::streetPerson(name[K],seed,t,place::run,place::rise,place::sill,place::deep);}
inline Maker maker(const std::string& n){return n=="stander"?&one<0>:n=="speaker"?&one<1>:n=="worker"?&one<2>:n=="seller"?&one<3>:n=="bencher"?&one<4>:n=="pilot"?&one<5>:n=="sweeper"?&one<6>:n=="talker"?&one<7>:n=="listener"?&one<8>:n=="climber"?&one<9>:nullptr;}
}
