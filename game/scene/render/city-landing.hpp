#pragma once
#include "city-terraces.hpp"
#include <cstdio>

namespace peri::metropolis::conurbation {
// A station sits at the intersection of the first terrace's two streets.
// The central carriageway stays clear of building envelopes and overpasses
// from the boarding deck all the way to orbit. Aim down the longer street.
inline int departures(const Directory& region){
    int count=0;
    for(const Town& t:region.towns){
        if(t.street.blocks.empty())continue;
        const Block& d=t.street.blocks.front();
        auto platform=stationGrade(t);
        auto local=t.chart();
        auto point=[&](Point p,double height){
            return colonies::point(world[t.body].pos)+local.base+
                local.dir({p.x,platform.y+height,p.z})*1.e-6;
        };
        Pt eye=point(d.p,96.);
        Pt aim=point(d.local(.90*d.x,0.),55.);
        std::printf("%d %016llx %.12f %.12f %.12f %.12f %.12f %.12f %.12f %.12f %.12f",
            t.body,(unsigned long long)t.seed,eye.x,eye.y,eye.z,aim.x,aim.y,aim.z,
            t.up.x,t.up.y,t.up.z);
        // An optional final field keeps the existing address format.
        // Fixed-width hex permits streaming by ordinary line readers.
        if(!t.power.plots.empty()){
            std::fputs(" G1",stdout);
            for(auto& q:t.power.plots)
                std::printf("%08x%08x%04x%04x%04x%04x",
                    unsigned(q.x),unsigned(q.z),unsigned(uint16_t(q.east)),unsigned(uint16_t(q.south)),
                    unsigned(q.width),unsigned(q.depth));
        }
        std::putchar('\n');
        count++;
    }
    return count;
}
}
