// The plant rule on Earth's real climate, to compare with mapped plant zones. Rows of 10 floats in (see Place), rows of community, water use, warm sum and shares out. Used by earth.py.
#include <cstdio>
#include <vector>
#include "../simulate/plants.hpp"
using namespace cw::life;
int main(int argc, char** argv) {
  if (argc != 3) return fprintf(stderr, "usage: earth in out\n"), 2;
  FILE* f = fopen(argv[1], "rb"); if (!f) return perror(argv[1]), 1; std::vector<Place> p; Place q; while (fread(&q, sizeof q, 1, f) == 1) p.push_back(q); fclose(f);
  struct Row { float community, used, warm_sum; Stand s; }; std::vector<Row> out(p.size()); const Sun earth{0.4091f, 365.25f, 1.013e5f};
#pragma omp parallel for schedule(dynamic, 256)
  for (size_t i = 0; i < p.size(); i++) { Climate c = year(p[i], earth); Stand s = settled(c); out[i] = {float(name(s, c, p[i])), c.used, c.warm_sum, s}; }
  f = fopen(argv[2], "wb"); if (!f || fwrite(out.data(), sizeof(Row), out.size(), f) != out.size() || fclose(f)) return perror(argv[2]), 1;
}
