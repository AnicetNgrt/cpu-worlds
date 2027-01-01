#pragma once
#include "retirement.hpp"
#include "nocturne.hpp"
#ifdef PERI_CIVIC
#include "habitat-skyline.hpp"
#include "rainfall.hpp"
#include "habitat-inlay.hpp"
#include "habitat-market-way.hpp"
// Load once, before the first network flight. Keep static constructors
// lazy in all other executables. These objects depend only on immutable
// world inputs, never the active pilot or the current simulation epoch.
#ifdef PART_STREET
void renderPrime(){
    using namespace peri;
    auto* raw=std::getenv("PERI_PRIME");
    int mode=raw?(std::atoi(raw)&7):7;
    if(!mode)return;
    if(meter::NightPlate::mode()>=2)(void)meter::NightPlate::table();
    // Prewarm the same immutable shooting and crown fields that the rays
    // use. Generating from the plant also covers a changed plant definition.
    using Trees=geo::Garden;
    constexpr int firstBank=15,shoots=bladeBank::shoots;
    const int count=(mode&1)?shoots+Trees::Scaffold::models:0;
    #pragma omp parallel for schedule(dynamic,1)
    for(int job=0;job<firstBank+count;++job){
        if(job==11&&(mode&1))(void)bladeMeasure::runnerExposure();
        if(job==12&&(mode&1))(void)geo::bladeSense::pigment[0];
        if(job==13&&(mode&1))(void)bladeMeasure::directions();
        if(job==14&&(mode&1))(void)geo::crownPopulation::survey();
        if(job>=firstBank){
            const int slot=job-firstBank;
            if(slot<shoots){
                using Shoots=Trees::Sprays;
                const int form=slot/Shoots::variants,variant=slot%Shoots::variants;
                const auto* shape=Shoots::brick(form,variant);
                (void)Shoots::relief(form,variant,shape->skeleton);
            }else{
                using Forms=Trees::CrownForms;
                const int index=slot-shoots,form=index/Forms::perKind;
                const int species=std::min(form,Forms::kinds-1);
                const uint8_t family=form==Forms::kinds?geo::birch::line|geo::crownPopulation::ecotype:0;
                (void)Forms::moments(species,index%Forms::perKind,family);
                (void)Forms::pick(species,index%Forms::perKind,family);
            }
            continue;
        }
        if(job<4&&mode&1){
            if(job==0)(void)geo::lithosphere::atlas();
            if(job==1)(void)geo::basin::levels();
            if(job==2)(void)geo::succession::atlas();
            if(job==3)(void)geo::fan::data();
        }
        // A remote planetary lens can reach the home climate before
        // the observer enters its local sector. Build annual terrain
        // means alongside other immutable charts before accepting views.
        if(job==10&&(mode&1))(void)geo::climate::annual();
        // Where towns cut into the rock: read from the places' files, for Gorge city 0.3 s that the first picture would wait for.
        if(job==7&&(mode&1))(void)opencut::towns();
        if(job>=4&&job<=6&&(mode&2)&&!retirement::portsClosed()){
            (void)metropolis::City::get(job==4,job-4);
        }
        // The layout and its upper-level BVH are independent of the
        // assigned camera. Prime them once with the other city data,
        // keeping all geometry and all lighting demand-paged as before.
        if(job>=8&&job<10&&(mode&2)&&metropolis::Skyline::enabled()){
            if(metropolis::retiredCapital(job==8?0:2))continue;
            (void)metropolis::Skyline::get(job==8?0:2);
            (void)metropolis::Municipal::get(job==8?0:2);
            // Share the existing terminal startup job. The first
            // street packet must not construct an entire survey.
            auto mask=metropolis::kerbside::streets();
            if(mask&1)(void)metropolis::kerbside::Crossings::atlas(job==8);
            if(mask&2)(void)metropolis::kerbside::MarketGrid::table(job==8);
            if(job==8&&metropolis::tide::enabled())(void)metropolis::tide::Tide::get();
        }
        if(job==7&&mode&4){
            (void)gr::geometry();
            (void)gr::spectrum();
            // The ring's diffuse return depends only on the immutable
            // optical profile. Leave no first-use quadrature in a flight.
            if(ephemeris::enabled())(void)ringshine::Table::get();
        }
    }
}
#endif
#endif
