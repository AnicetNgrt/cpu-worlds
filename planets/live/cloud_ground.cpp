// Sample the surface and climate under the same weather cells as the rays.
// Each output row holds fields at the cell centre. Run with the worker's
// data environment, so a change of ground changes the weather it drives.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "core.h"
#include "terrain.hpp"
namespace peri { using namespace std; }
#include "simd.hpp"
#include "ranges.hpp"
#include "erosion.hpp"
#include "craters.hpp"
#include "dunes.hpp"
#include "frame.hpp"
#include "cloud_ground.hpp"

int main(int argc,char** argv){
    if(argc!=2) return std::fprintf(stderr,"cloud_ground cells_per_side > surface.bin\n"),2;
    const int n=std::atoi(argv[1]);
    if(n<16||n>4096) return 2;
    std::vector<cw::live::Surface> out(size_t(6)*n*n);
    #pragma omp parallel for schedule(dynamic,4)
    for(int row=0;row<6*n;row++) for(int x=0;x<n;x++){
        auto u=cw::live::to_game(cw::cell_direction(n,{row/n,x,row%n}));
        auto r=peri::rain::yearly(u.x,u.y,u.z);
        auto h=peri::geo::hydro::elevation(u.x,u.y,u.z)-peri::geo::hydro::sea;
        out[size_t(row)*n+x]={float(h),float(r.warmth),float(r.rain),float(r.evaporation),float(r.cloud)};
    }
    return std::fwrite(out.data(),sizeof(out.front()),out.size(),stdout)!=out.size()||std::fflush(stdout);
}
