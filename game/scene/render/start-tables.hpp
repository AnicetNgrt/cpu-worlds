#pragma once
// Included at the end of scene.cpp, before civ-prepare.hpp. Tables of which the
// program has one for its whole life, and which the first pictures read. Until
// now the first thread that came to one made it while all others waited there,
// at one table after the other. Make them before the first job, side by side.
// Same functions, same inputs: none of them reads a camera, a clock, the
// weather or a mission. What renderPrime() or warmSettlements() has made
// already costs nothing here. Called last in peri_civ_prepare(): the places
// stand, as they do when the first picture comes.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <thread>
#include <vector>
namespace peri::starttables {
struct Job {const char* name;void (*make)();};
inline void all(){
    using Shoots=geo::Garden::Sprays;
    // The long ones first. A table that needs another one waits for it, or makes it.
    static const Job jobs[]={
        {"island list",[]{(void)geo::isles::chart();}},
        {"rock steps, climate",[]{(void)rocksteps::climate();}},
        {"bent rays and star lights",[]{gr::prepare();}},
        {"yearly climate",[]{(void)geo::climate::annual();}},
        {"water levels",[]{(void)geo::basin::levels();}},
        {"rock layers",[]{(void)geo::lithosphere::atlas();}},
        {"forest succession",[]{(void)geo::succession::atlas();}},
        {"debris fans",[]{(void)geo::fan::data();}},
        {"towns of the sea world",[]{(void)metropolis::settlements(0);}},
        {"towns of the moon",[]{(void)metropolis::settlements(2);}},
        {"towns of Vesper",[]{(void)metropolis::settlements(3);}},
        {"towns of Glacia",[]{(void)metropolis::settlements(4);}},
        {"air of Vesper",[]{(void)spectral::Vesper::ambient();}},
        {"sunlight through air, sea world",[]{(void)radiometry::solar(0);}},
        {"sunlight through air, Vesper",[]{(void)radiometry::solar(3);}},
        {"sunlight through air, Glacia",[]{(void)radiometry::solar(4);}},
        {"sunlight past the sea world",[]{(void)radiometry::GasPath::orbit(0);}},
        {"sunlight past Vesper",[]{(void)radiometry::GasPath::orbit(3);}},
        {"sunlight past Glacia",[]{(void)radiometry::GasPath::orbit(4);}},
        {"sky energy, sea world",[]{const radiometry::Coefficients q(0);(void)q;}},
        {"sky energy, Vesper",[]{const radiometry::Coefficients q(3);(void)q;}},
        {"sky energy, Glacia",[]{const radiometry::Coefficients q(4);(void)q;}},
        {"blocks of the rings",[]{if(::ephemeris::enabled()){(void)ringsim::Pieces::get();(void)ringsim::Shapes::get();}}},
        {"light of the rings",[]{if(::ephemeris::enabled())(void)ringshine::Table::get();}},
        {"cloud slab of Aurelia",[]{(void)Aurelia::Slab::get();}},
        {"mountain ranges",[]{(void)ranges::directory();}},
        {"rock steps",[]{(void)rocksteps::table();}},
        {"gullies",[]{(void)erosion::projection();}},
        {"cloud cells",[]{(void)met::lobes();}},
        {"short waves",[]{(void)geo::CapillarySea::bank();}},
        {"lake waves",[]{(void)geo::limnology::Basin::shapes();}},
        {"ice reserves",[]{(void)geo::iceplates::clearance(1.,0.,0.);}},
        {"places without animals",[]{(void)fauna::space::built(0,{},0.);(void)fauna::space::reserved(0,{},0.);}},
        {"leaves of far beds",[]{(void)geo::Garden::CivFar::relief();}},
        {"shoots of near trees",[]{for(int form=0;form<8;++form)for(int k=0;k<Shoots::variants;++k)(void)Shoots::album(form,k);}},
    };
    constexpr int count=int(std::size(jobs));
    using clock=std::chrono::steady_clock;
    const auto since=[](clock::time_point t){return std::chrono::duration<double,std::milli>(clock::now()-t).count();};
    const auto begun=clock::now();const long before=civtrim::held();
    double took[count]{},maps=0;std::atomic<int> next{0},left{0};
    const auto work=[&]{
        for(int i;(i=next.fetch_add(1))<count;){
            const auto t=clock::now();
            try{jobs[i].make();}catch(...){left.fetch_add(1);}      // made at first sight, as before
            took[i]=since(t);
        }
    };
    std::vector<std::thread> crew;
    for(unsigned k=1,n=std::min(16u,std::max(1u,std::thread::hardware_concurrency()));k<n;++k)crew.emplace_back(work);
    // The far sky and the relief use the thread team of the thread that calls:
    // only here, or each helper would leave a team of its own behind.
    try{(void)::peri_host_maps();}catch(...){left.fetch_add(1);}
    maps=since(begun);
    work();for(auto& t:crew)t.join();
    std::fprintf(stderr,"PERI_TABLES: %d tables, %d left, %.0f ms, %ld MiB; far sky and relief %.0f ms",count+1,left.load(),since(begun),civtrim::held()-before,maps);
    for(int i=0;i<count;++i)if(took[i]>=1.)std::fprintf(stderr,", %s %.0f",jobs[i].name,took[i]);
    std::fputs("\n",stderr);
}
}
