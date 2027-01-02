// c++ -std=c++17 -Wall -Wextra -Werror game/test/field-moments.cpp
#include "../scene/render/field-moments.hpp"
#include <cassert>
#include <cmath>

using peri::footprint::FieldMoment;
template<class Response,class... Args>
static double mean(Response response,Args... terms){
    return peri::footprint::resolveFields([](double v){return std::sqrt(v);},
        [](double v){return v>0;},response,terms...);
}

int main(){
    using M=FieldMoment<double>;
    const M x{.5,.75},y{-3.,1.25},z{.25,4.};
    auto near=[](double value,double target){assert(std::abs(value-target)<2.e-11);};
    int calls=0;
    near(mean([&](double v){++calls;return v;},M{3.,0.}),3.);
    assert(calls==1);
    // No ordering, field count or resolution assumption. The last source
    // remains resolved while the others become invisible individually.
    auto m=[](double a,double b,double c){return a*a+b*c+a*b*b+2.*a*c*c;};
    near(mean(m,x,y,z),1.-.75+.5*10.25+4.0625);
    near(mean(m,x,y,M{.25,0.}),1.-.75+.5*10.25+.0625);
    near(mean([](double a){return a*a*a;},x),.125+3.*.5*.75);
    near(mean([](double a,double b){return a*b;},y,z),-.75);
    near(mean([](double a,double b){return a*b*b;},x,z),.5*4.0625);
    near(mean([](double a,double b){return a*a+b*b;},x,z),5.0625);
    near(mean([](double a,double b){return a*a+b*b;},x,M{0.,0.}),1.);
}
