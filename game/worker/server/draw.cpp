// The live game's own worker with another way in: draws pictures from camera files instead of a gateway's orders.
// draw CAMERAS THREADS [primed]   reads lines "NAME REPEATS [OUT.ppm [TILES.bin]] [wide=64 high=32 rows=8 share=0/1]" and answers one JSON line per picture.
// wide, high: a tile, what one thread takes at a time. rows: of one call of the renderer. share=K/N: only the K-th of N equal parts, as one of N machines would draw. Working folder holds flux/ and aircache/.
#define main worker_main
#include "main.cpp"
#undef main
#include "page-glow.hpp"
#include <dirent.h>
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <sys/resource.h>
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
struct Way { int wide = 64, high = 32, rows = 8, part = 0, parts = 1; };
// What a picture cost beside its tiles: before the first one, and the time threads had nothing left to do.
struct Spent { double begin = 0, idle = 0; };
// What the processor itself counts for one thread. Neighbours on the same machine change CPU-seconds by half, but hardly these.
struct Counter {
    int fd[2];
    Counter() { for (int i = 0; i < 2; ++i) { perf_event_attr a{}; a.size = sizeof a; a.type = PERF_TYPE_HARDWARE; a.config = i ? PERF_COUNT_HW_CACHE_MISSES : PERF_COUNT_HW_INSTRUCTIONS; a.exclude_kernel = a.exclude_hv = 1;
        fd[i] = int(syscall(SYS_perf_event_open, &a, 0, -1, -1, PERF_FLAG_FD_CLOEXEC)); } }
    ~Counter() { for (int f : fd) if (f >= 0) ::close(f); }
    long long operator()(int i) const { long long n = 0; return fd[i] >= 0 && ::read(fd[i], &n, 8) == 8 ? n : 0; }
};
static std::atomic<long long> counted[2]; // instructions and cache misses of the last picture, 0 where the machine does not say
static peri_glow::Grid lights; // of the last picture
static bool draw(const Camera& c, uint8_t* rgb, int threads, const Way& way, float* cost, Spent& spent) {
    const int nx = (c.w + way.wide - 1) / way.wide, ny = (c.h + way.high - 1) / way.high, n = nx * ny;
    std::atomic<int> next{int(int64_t(n) * way.part / way.parts)}; const int last = int(int64_t(n) * (way.part + 1) / way.parts);
    std::atomic<bool> bad{false}; std::vector<double> done(static_cast<size_t>(threads));
    const double from = seconds(CLOCK_MONOTONIC); renderBeamBegin(&c, 1); spent.begin = seconds(CLOCK_MONOTONIC) - from;
    counted[0] = counted[1] = 0; lights.reset(0, 0, c.w, c.h);
    #pragma omp parallel num_threads(threads)
    {
        const peri_glow::Scope shine(lights); const Counter count; const long long before[2] = {count(0), count(1)};
        for (int j; (j = next++) < last;) {
            const int x0 = j % nx * way.wide, y0 = j / nx * way.high, x1 = std::min(c.w, x0 + way.wide), y1 = std::min(c.h, y0 + way.high);
            const double a = seconds(CLOCK_THREAD_CPUTIME_ID);
            peri::colonies::Aperture all{}; all.include({0, c.w, 0, c.h}); peri::colonies::workerFrame = all;
            peri::geo::gardenPieces = {}; peri::geo::gardenBand = {0, c.h, 0, c.w};
            try { for (int y = y0; y < y1; y += way.rows) renderStrided(c, x0, x1, y, std::min(y1, y + way.rows), rgb + 3 * (size_t(y) * c.w + x0), c.w); } catch (...) { bad = true; }
            peri::geo::gardenPieces = {}; peri::geo::gardenBand = {}; peri::colonies::workerFrame = {};
            cost[j] = float(seconds(CLOCK_THREAD_CPUTIME_ID) - a);
        }
        done[size_t(omp_get_thread_num())] = seconds(CLOCK_MONOTONIC);
        for (int i = 0; i < 2; ++i) counted[i] += count(i) - before[i];
    }
    const double end = *std::max_element(done.begin(), done.end()); spent.idle = 0; for (double t : done) spent.idle += end - t;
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
    std::vector<uint8_t> rgb; std::vector<float> cost; char line[1024];
    while (fgets(line, sizeof line, stdin)) {
        std::vector<std::string> word; Way way; { std::istringstream in(line); for (std::string w; in >> w;) if (sscanf(w.c_str(), "wide=%d", &way.wide) + sscanf(w.c_str(), "high=%d", &way.high) + sscanf(w.c_str(), "rows=%d", &way.rows) + sscanf(w.c_str(), "share=%d/%d", &way.part, &way.parts) <= 0) word.push_back(w); }
        if (word.empty()) continue;
        const std::string name = word[0], out = word.size() > 2 ? word[2] : "", tiles = word.size() > 3 ? word[3] : ""; const int repeats = word.size() > 1 ? atoi(word[1].c_str()) : 1;
        if (way.wide < 16 || way.wide % 16 || way.high < 1 || way.rows < 1 || way.parts < 1 || way.part < 0 || way.part >= way.parts) { printf("{\"error\":\"no such tiles\"}\n"); fflush(stdout); continue; }
        const Entry* e = nullptr; for (auto& x : entries) if (name == x.name) e = &x;
        if (!e) { printf("{\"error\":\"no camera %s\"}\n", name.c_str()); fflush(stdout); continue; }
        const Camera& c = e->camera; state(c.preciseTime()); rgb.assign(size_t(c.w) * c.h * 3, 0); const size_t n = size_t((c.w + way.wide - 1) / way.wide) * size_t((c.h + way.high - 1) / way.high);
        for (int r = 0; r < repeats; ++r) {
            cost.assign(n, 0); Spent spent; rusage u0, u1; getrusage(RUSAGE_SELF, &u0);
            const double w = seconds(CLOCK_MONOTONIC), p = seconds(CLOCK_PROCESS_CPUTIME_ID); const bool ok = draw(c, rgb.data(), threads, way, cost.data(), spent);
            const double wall = seconds(CLOCK_MONOTONIC) - w, cpu = seconds(CLOCK_PROCESS_CPUTIME_ID) - p; getrusage(RUSAGE_SELF, &u1); double sum = 0; float most = 0; for (float x : cost) sum += x, most = std::max(most, x);
            const double sys = double(u1.ru_stime.tv_sec - u0.ru_stime.tv_sec) + double(u1.ru_stime.tv_usec - u0.ru_stime.tv_usec) * 1e-6;
            printf("{\"name\":\"%s\",\"run\":%d,\"ok\":%s,\"wall_ms\":%.1f,\"cpu_s\":%.3f,\"tiles_cpu_s\":%.3f,\"worst_tile_ms\":%.1f,\"begin_ms\":%.2f,\"idle_core_s\":%.3f,\"system_s\":%.3f,\"faults\":%ld,\"waits\":%ld,\"instructions_g\":%.2f,\"misses_m\":%.0f}\n", name.c_str(), r, ok ? "true" : "false", wall * 1e3, cpu, sum, most * 1e3, spent.begin * 1e3, spent.idle, sys, u1.ru_minflt - u0.ru_minflt, u1.ru_nvcsw - u0.ru_nvcsw, counted[0] * 1e-9, counted[1] * 1e-6); fflush(stdout);
        }
        if (!out.empty() && out != "-") { page_glow::lay(lights, rgb.data(), c.w, c.h); std::FILE* o = std::fopen(out.c_str(), "wb"); fprintf(o, "P6 %d %d 255\n", c.w, c.h); std::fwrite(rgb.data(), 1, rgb.size(), o); std::fclose(o); }
        if (!tiles.empty()) { std::FILE* o = std::fopen(tiles.c_str(), "wb"); std::fwrite(cost.data(), 4, n, o); std::fclose(o); }
    }
    fflush(stdout); peri_civ_shutdown(); _exit(0);
}
#endif
