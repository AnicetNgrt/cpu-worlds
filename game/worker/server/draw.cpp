// The live game's own worker with another way in: draws pictures from camera files instead of a gateway's orders.
// draw CAMERAS THREADS [primed]   reads lines "NAME REPEATS [OUT.ppm [TILES.bin]]" and answers one JSON line per picture. Working folder holds flux/ and aircache/.
#define main worker_main
#include "main.cpp"
#undef main
#include <dirent.h>
namespace bench {
struct Entry { char name[64]; Camera camera; };
static std::vector<Entry> entries;
struct File { unsigned channel, session, seq; uint32_t size; };
static std::vector<File> files(const char* dir, const char* form, int fields) {
    std::vector<File> v; DIR* d = opendir(dir); if (!d) return v;
    while (auto* e = readdir(d)) { File f{}; const int n = fields == 3 ? sscanf(e->d_name, form, &f.channel, &f.session, &f.seq) : sscanf(e->d_name, form, &f.channel, &f.seq);
        if (n != fields) continue;
        std::FILE* g = std::fopen((std::string(dir) + "/" + e->d_name).c_str(), "rb"); std::fseek(g, 0, SEEK_END); f.size = uint32_t(std::ftell(g)); std::fclose(g); v.push_back(f); }
    closedir(d); std::sort(v.begin(), v.end(), [](const File& a, const File& b) { return a.channel != b.channel ? a.channel < b.channel : a.seq < b.seq; });
    return v;
}
// The same weather, sea, trains and people for every picture, whatever hour its camera has.
static void state(double t) {
    static double now = -1; if (t == now) return; now = t;
    static const auto air = files("aircache", "air-%u-%u.bin", 2), flux = files("flux", "%u-%u-%u.dat", 3);
    for (unsigned c = 0; c < 2; ++c) { std::vector<File> f; for (auto& x : air) if (x.channel == c) f.push_back(x);
        for (size_t i = f.size() < 2 ? 0 : f.size() - 2, first = 1; i < f.size(); ++i, first = 0)
            if (!atmosphere::fields[c].load(int(c), f[i].seq, float(t - (first ? 15 : 5)), 10, first, field_ahead::read)) fprintf(stderr, "no air %u %u\n", c, f[i].seq); }
    kestrel::timeline.used = 0; worker_models::clear(); braid::timeline.reset();
    for (unsigned c = 2; c < 10; ++c) { std::vector<File> f; for (auto& x : flux) if (x.channel == c) f.push_back(x);
        const double period = c == 3 || c == 4 ? 6.4 : c == 5 ? 1 : .5;
        for (size_t i = f.size() < 2 ? 0 : f.size() - 2, first = 1; i < f.size(); ++i, first = 0)
            if (!worker_models::apply(c, f[i].seq, {f[i].session, f[i].size, t + (first ? -.5 : .5) * period, unsigned(first), 0})) fprintf(stderr, "no state %u %u\n", c, f[i].seq); }
}
static double seconds(clockid_t c) { timespec t; clock_gettime(c, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static bool draw(const Camera& c, uint8_t* rgb, int threads, float* cost) {
    constexpr int wide = 64, high = 32; const int nx = (c.w + wide - 1) / wide, ny = (c.h + high - 1) / high;
    std::atomic<int> next{0}; std::atomic<bool> bad{false};
    renderBeamBegin(&c, 1);
    #pragma omp parallel num_threads(threads)
    for (int j; (j = next++) < nx * ny;) {
        const int x0 = j % nx * wide, y0 = j / nx * high, x1 = std::min(c.w, x0 + wide), y1 = std::min(c.h, y0 + high);
        const double a = seconds(CLOCK_THREAD_CPUTIME_ID);
        peri::colonies::Aperture all{}; all.include({0, c.w, 0, c.h}); peri::colonies::workerFrame = all;
        peri::geo::gardenPieces = {}; peri::geo::gardenBand = {0, c.h, 0, c.w};
        try { for (int y = y0; y < y1; y += 8) renderStrided(c, x0, x1, y, std::min(y1, y + 8), rgb + 3 * (size_t(y) * c.w + x0), c.w); } catch (...) { bad = true; }
        peri::geo::gardenPieces = {}; peri::geo::gardenBand = {}; peri::colonies::workerFrame = {};
        cost[j] = float(seconds(CLOCK_THREAD_CPUTIME_ID) - a);
    }
    return !bad;
}
static bool start(int threads, bool primed) {
    omp_set_num_threads(threads); omp_set_dynamic(0);
    int fd = peri_live_sky(); char atlas[64]{}; if (fd >= 0) std::snprintf(atlas, sizeof atlas, "/proc/self/fd/%d", fd);
    size_t cells = 0; const uint32_t* grid = peri_live_annual(&cells);
    const bool ready = peri_bind_assets_with_climate(grid, cells, fd >= 0 ? atlas : nullptr) && peri_warm_sky();
    if (fd >= 0) ::close(fd);
    if (!ready || !preparePlaces()) return false;
    Camera warm{8, 8, 0, .55f, {0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, 0, {}}; uint8_t sample[24]; render(warm, 0, 1, sample);
    if (primed && (!primePlaces() || !primeLandings())) return false;
    renderPrime(); warmSettlements(); worker_memory::prepare(threads); memory_keeper::begin();
    return true;
}
}
#ifndef CPUW_PLAYER // benchmark/player.cpp brings its own
int main(int argc, char** argv) {
    using namespace bench;
    if (argc < 3) return 2;
    const int threads = atoi(argv[2]); const double t0 = seconds(CLOCK_MONOTONIC);
    std::FILE* f = std::fopen(argv[1], "rb"); if (!f) return 3;
    for (Entry e; std::fread(e.name, 64, 1, f) == 1 && std::fread((void*)&e.camera, sizeof(Camera), 1, f) == 1;) entries.push_back(e);
    if (!start(threads, argc > 3 && !strcmp(argv[3], "primed"))) return 4;
    printf("{\"ready_s\":%.1f,\"cameras\":%zu}\n", seconds(CLOCK_MONOTONIC) - t0, entries.size()); fflush(stdout);
    std::vector<uint8_t> rgb; std::vector<float> cost(4096); char line[1024];
    while (fgets(line, sizeof line, stdin)) {
        char name[64]{}, out[400]{}, tiles[400]{}; int repeats = 1; if (sscanf(line, "%63s %d %399s %399s", name, &repeats, out, tiles) < 1) continue;
        const Entry* e = nullptr; for (auto& x : entries) if (!strcmp(x.name, name)) e = &x;
        if (!e) { printf("{\"error\":\"no camera %s\"}\n", name); fflush(stdout); continue; }
        const Camera& c = e->camera; state(c.preciseTime()); rgb.assign(size_t(c.w) * c.h * 3, 0);
        for (int r = 0; r < repeats; ++r) {
            const double w = seconds(CLOCK_MONOTONIC), p = seconds(CLOCK_PROCESS_CPUTIME_ID); const bool ok = draw(c, rgb.data(), threads, cost.data());
            const double wall = seconds(CLOCK_MONOTONIC) - w, cpu = seconds(CLOCK_PROCESS_CPUTIME_ID) - p; const int n = (c.w + 63) / 64 * ((c.h + 31) / 32); double sum = 0; float most = 0; for (int i = 0; i < n; ++i) sum += cost[i], most = std::max(most, cost[i]);
            printf("{\"name\":\"%s\",\"run\":%d,\"ok\":%s,\"wall_ms\":%.1f,\"cpu_s\":%.3f,\"tiles_cpu_s\":%.3f,\"worst_tile_ms\":%.1f}\n", name, r, ok ? "true" : "false", wall * 1e3, cpu, sum, most * 1e3); fflush(stdout);
        }
        if (*out) { std::FILE* o = std::fopen(out, "wb"); fprintf(o, "P6 %d %d 255\n", c.w, c.h); std::fwrite(rgb.data(), 1, rgb.size(), o); std::fclose(o); }
        if (*tiles) { std::FILE* o = std::fopen(tiles, "wb"); std::fwrite(cost.data(), 4, size_t((c.w + 63) / 64 * ((c.h + 31) / 32)), o); std::fclose(o); }
    }
    fflush(stdout); peri_civ_shutdown(); _exit(0);
}
#endif
