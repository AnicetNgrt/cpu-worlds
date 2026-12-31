// The live game's own renderer, which also says how far away each pixel is.
// look CAMERAS THREADS      CAMERAS as game/draw/views.mjs writes them. Reads lines "NAME PICTURE.ppm FAR.f32", either may be "-", and answers one line of JSON each.
// FAR: width x height floats, metres along the ray from the eye to what is drawn there. Sky is 1e11 or so. Glass, smoke and leaves in front do not count, water does.
#define CPUW_PLAYER
#include "draw.cpp"
#include "../scene/render/between-target.hpp"
int main(int argc, char** argv) {
    using namespace bench;
    if (argc < 3) return 2;
    const int threads = atoi(argv[2]); const double t0 = seconds(CLOCK_MONOTONIC);
    std::FILE* f = std::fopen(argv[1], "rb"); if (!f) return 3;
    for (Entry e; std::fread(e.name, 64, 1, f) == 1 && std::fread((void*)&e.camera, sizeof(Camera), 1, f) == 1;) entries.push_back(e);
    std::fclose(f);
    if (!start(threads, false)) return 4;
    printf("{\"ready_s\":%.1f,\"cameras\":%zu}\n", seconds(CLOCK_MONOTONIC) - t0, entries.size()); fflush(stdout);
    std::vector<uint8_t> rgb; std::vector<float> away; char line[1024];
    while (fgets(line, sizeof line, stdin)) {
        char name[64], picture[400], far[400]; if (sscanf(line, "%63s %399s %399s", name, picture, far) != 3) continue;
        const Entry* e = nullptr; for (auto& x : entries) if (!strcmp(x.name, name)) e = &x;
        if (!e) { printf("{\"error\":\"no camera %s\"}\n", name); fflush(stdout); continue; }
        const Camera c = carried(e->camera); state(c.preciseTime()); rgb.assign(size_t(c.w) * c.h * 3, 0); away.assign(size_t(c.w) * c.h, 0);
        constexpr int wide = 64, high = 16; const int nx = (c.w + wide - 1) / wide, n = nx * ((c.h + high - 1) / high); std::atomic<int> next{0}; std::atomic<bool> bad{false};
        const double from = seconds(CLOCK_MONOTONIC); renderBeamBegin(&c, 1); lights.reset(0, 0, c.w, c.h);
        #pragma omp parallel num_threads(threads)
        {
            const peri_glow::Scope shine(lights); const between::Scope keep({away.data(), 0, 0, c.w, c.h});
            for (int j; (j = next++) < n;) {
                const int x0 = j % nx * wide, y0 = j / nx * high; peri::colonies::Aperture all{}; all.include({0, c.w, 0, c.h}); peri::colonies::workerFrame = all;
                peri::geo::gardenPieces = {}; peri::geo::gardenBand = {0, c.h, 0, c.w};
                try { renderStrided(c, x0, std::min(c.w, x0 + wide), y0, std::min(c.h, y0 + high), rgb.data() + 3 * (size_t(y0) * c.w + x0), c.w); } catch (...) { bad = true; }
                peri::geo::gardenBand = {}; peri::colonies::workerFrame = {};
            }
        }
        const double wall = seconds(CLOCK_MONOTONIC) - from;
        if (strcmp(picture, "-")) { page_glow::lay(lights, rgb.data(), c.w, c.h); std::FILE* o = std::fopen(picture, "wb"); if (!o) return 5; fprintf(o, "P6 %d %d 255\n", c.w, c.h); std::fwrite(rgb.data(), 1, rgb.size(), o); std::fclose(o); }
        if (strcmp(far, "-")) { std::FILE* o = std::fopen(far, "wb"); if (!o) return 5; std::fwrite(away.data(), 4, away.size(), o); std::fclose(o); }
        printf("{\"name\":\"%s\",\"ok\":%s,\"wall_ms\":%.1f}\n", name, bad ? "false" : "true", wall * 1e3); fflush(stdout);
    }
    fflush(stdout); peri_civ_shutdown(); _exit(0);
}
