// The plant rule at a list of places. Rows of floats in (see Place), rows of community, water use, warm sum and shares out. Used by earth.py on Earth's real climate and by biomes.py on ours.
// earth in out [tilt in degrees, days of a year, air pressure in Pa]
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../simulate/plants.hpp"
using namespace cw::life;
int main(int argc, char** argv) {
  if (argc != 3 && argc != 6) return fprintf(stderr, "usage: earth in out [tilt days pressure]\n"), 2;
  FILE* f = fopen(argv[1], "rb"); if (!f) return perror(argv[1]), 1; std::vector<Place> p; Place q; while (fread(&q, sizeof q, 1, f) == 1) p.push_back(q); fclose(f);
  struct Row { float community, used, warm_sum; Stand s; }; std::vector<Row> out(p.size()); const Sun sun = argc == 6 ? Sun{float(atof(argv[3]) * 0.01745329), float(atof(argv[4])), float(atof(argv[5]))} : Sun{0.4091f, 365.25f, 1.013e5f};
#pragma omp parallel for schedule(dynamic, 256)
  for (size_t i = 0; i < p.size(); i++) {
    const Climate usual = year(p[i], sun); Row r; r.warm_sum = usual.warm_sum; r.s = mixed(p[i], sun, r.used); r.community = float(name(r.s, usual, p[i])); out[i] = r;
  }
  f = fopen(argv[2], "wb"); if (!f || fwrite(out.data(), sizeof(Row), out.size(), f) != out.size() || fclose(f)) return perror(argv[2]), 1;
}
