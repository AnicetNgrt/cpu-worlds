// The live game's own land and sea on our cells: its area-average height, the one its yearly climate is made from. land <data> <level>
// Built inside the game's scene folder, see README.md. Reads the same data files as the game (PERI_CRUST and so on).
#include <fstream>
#include "core.h"
#include "terrain.hpp"
#include "frame.hpp"
namespace peri::geo {  // the big shapes at a point of the unit sphere, m above the sea; bands under some 100 km stand at their mean
static double elevation(double x,double y,double z){
    constexpr double r=planets[0][0]*1.e6;
    double h=planets[0][1]-planets[0][2],plate=0,previous=0;
    for(int k=0;k<2;k++){
        Stratum field;
        previous=field.setup(0,k,r*x,r*y,r*z,previous,{});
        h+=amplitude(0,k)*previous;
        plate+=previous*basinWeight[k];
    }
    for(int k=2;k<octaves;k++){
        h+=spectra[0][k].mean*amplitude(0,k);
        if(k<4)plate+=spectra[0][k].mean*basinWeight[k];
    }
    double folded=0.;
    for(int k=3;k<=(plates::pelagos().bed?8:6);k++)folded+=spectra[0][k].mean*amplitude(0,k);
    h+=lithosphere::adjust(r*x,r*y,r*z,folded);
    double b=std::clamp((plate-basinEdge)/basinRange,0.,1.);
    return h+basinDepth*(b*b*(3.-2.*b)-1.)+terrane::height(r*x,r*y,r*z,plate);
}
}
int main(int argc, char** argv) {
  if (argc < 3) return 2;
  cw::World w(argv[1], cw::PELAGOS, atoi(argv[2])); auto ground = w.field("ground"), water = w.field("water"), ice = w.field("ice"); const auto& g = w.grid; double land = 0, all = 0, top = 0, deep = 0;
#pragma omp parallel for schedule(dynamic, 256) reduction(+ : land, all) reduction(max : top) reduction(min : deep)
  for (int64_t i = 0; i < g.cells; i++) {
    const cw::V3 d = cw::live::to_game(g.middle(i)); const double h = peri::geo::elevation(d.x, d.y, d.z), a = g.area(i);
    ground[i] = float(h); water[i] = float(std::max(0.0, -h)); ice[i] = 0; all += a; if (h > 0) land += a; top = std::max(top, h); deep = std::min(deep, h);
  }
  printf("land %.1f%%, %.0f to %.0f m\n", 100 * land / all, deep, top);
}
