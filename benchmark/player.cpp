// Flies flights with the live game's own renderer, as fast as it can draw them, on one VM.
//   player WORLD
// WORLD    31 recorded seconds of weather, sea, trains, people and stones. "events" says when each one arrives, counted from
//          the start, so one recording serves every flight at the flight's own hour.
// Getting ready takes minutes, so one player flies many flights. Each line it reads is one: TRACK PICTURES [FILE]
// TRACK    one Camera after another, 24 for each second. The first LEAD only warm up.
// PICTURES how many are timed, spread evenly. The renderer keeps work from one picture to the next, so the WARM before each
//          are drawn too, but not timed. FROM-TO instead makes a film of that part of the flight, and nothing is timed.
//          "each": the track is no flight. Every view is drawn once, or refused if it has no numbers, see views().
// FILE     where to put the film, or the timed pictures: three bytes for each pixel, one picture after the other.
// Answers each with one line of JSON. "fps" is what 16 cores of our own would give: hosts are shared, and a VM often gets half
// of its cores' time or less. The clock that the threads really got (cycles / seconds on a core) is set right to CLOCK.
// "raw_fps" is by the wall.
#define CPUW_PLAYER
#include "draw.cpp"
#include <dirent.h>
#include <fcntl.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <cinttypes>
#include <csignal>

constexpr int LEAD = 8, RATE = 24, WARM = 2;
constexpr double CLOCK = 3.83e9; // cycles per second of a busy core on a host that nobody else uses

// A crash says where it was: the stack of the thread that died, then those of all others, one line each. +0x... are addresses in this program, which
// line.py turns into names. place-store.cpp catches SIGSEGV and SIGBUS for its own pages and hands all others on to the handler that was there before: this one.
extern "C" char __executable_start, etext;
extern "C" int backtrace(void**, int); // as in execinfo.h, which the compiler of FTLC does not have

static void stack(const char* what, int number, const void* at) {
    void* frames[24];
    char line[900];
    const int n = backtrace(frames, 24);
    int used = std::snprintf(line, sizeof line, "%s %d at %p:", what, number, at);
    for (int i = 2; i < n; ++i) { // without this function and the handler
        const char* p = static_cast<char*>(frames[i]);
        used += p >= &__executable_start && p < &etext ? std::snprintf(line + used, sizeof line - used, " +0x%zx", size_t(p - &__executable_start)) : std::snprintf(line + used, sizeof line - used, " lib");
    }
    line[used++] = '\n';
    if (write(2, line, used) < 0) return;
}

constexpr unsigned PATIENCE = 180; // seconds for one picture. A program that hangs ends as one that crashes: with SIGALRM, and the stacks of all threads.
// The slowest timed picture of 47,505 good runs took 41 s, on a VM that lost most of its time to its host

static bool works(int thread) {
    char name[40], text[200] = {};
    std::snprintf(name, sizeof name, "/proc/self/task/%d/stat", thread);
    const int f = open(name, O_RDONLY);
    if (f < 0) return false;
    const char* end = read(f, text, sizeof text - 1) > 0 ? strrchr(text, ')') : nullptr;
    close(f);
    return end && end[1] && (end[2] == 'R' || end[2] == 'D'); // it computes, or waits for the disk
}

static void died(int signal_, siginfo_t* info, void*) {
    static std::atomic<int> first{0};
    if (first.exchange(1)) for (;;) pause(); // another thread is telling already
    stack("PLAYER died of signal", signal_, info ? info->si_addr : nullptr);
    // Those that work come first and those that wait after them: worker.py keeps the first 6,000 characters
    int waiting[256], n = 0;
    if (DIR* d = opendir("/proc/self/task")) {
        while (const dirent* e = readdir(d))
            if (const int id = atoi(e->d_name); id > 0 && id != syscall(SYS_gettid)) {
                if (n == 256 || works(id)) syscall(SYS_tgkill, getpid(), id, SIGUSR2);
                else waiting[n++] = id;
            }
        closedir(d);
    }
    usleep(250000);
    while (n) syscall(SYS_tgkill, getpid(), waiting[--n], SIGUSR2);
    usleep(250000);
    signal(signal_, SIG_DFL);
    raise(signal_);
}

__attribute__((constructor(101))) static void listen() {
    void* one[1];
    backtrace(one, 1); // the first call loads a library, which a dying program cannot
    struct sigaction a = {};
    a.sa_flags = SA_SIGINFO | SA_NODEFER | SA_ONSTACK | SA_RESTART;
    a.sa_sigaction = [](int, siginfo_t*, void*) { stack("PLAYER thread", int(syscall(SYS_gettid)), nullptr); };
    sigaction(SIGUSR2, &a, nullptr);
    a.sa_sigaction = died;
    for (int s : {SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE, SIGALRM}) sigaction(s, &a, nullptr);
}

struct Event { int tick; char kind; unsigned channel, seq, session, size, crc, reset; double at, length; };

[[noreturn]] static void quit(const char* why) {
    if (why) printf("{\"error\":\"%s\"}\n", why);
    fflush(stdout);
    _exit(why ? 1 : 0);
}

static bool take(const std::string& name, void* to, size_t size) {
    std::FILE* f = std::fopen(name.c_str(), "rb");
    const bool ok = f && std::fread(to, 1, size, f) == size;
    if (f) std::fclose(f);
    return ok;
}

// What the gateway's messages do in the live worker. from: the flight's first second.
static bool arrive(const Event& e, double from) {
    const double at = from + e.at;
    if (e.kind == 'a') return atmosphere::fields[e.channel].load(int(e.channel), e.seq, float(at), float(e.length), e.reset, field_ahead::read);
    if (e.kind == 'm') return worker_models::apply(e.channel, e.seq, {e.session, e.size, at, e.reset, e.crc});
    if (e.kind == 's') {
        static kestrel::Record r;
        r.start = at;
        return take("stones/" + std::to_string(e.seq), &r.data, sizeof r.data) && kestrel::timeline.insert(r);
    }
    static std::vector<uint8_t> ice(e.size);
    if (!take("ice/" + std::to_string(e.seq), ice.data(), e.size)) return false;
    for (unsigned k = 0, part = e.size / 12; k < 12; ++k) {
        void* to = braid::timeline.prepare(e.seq, k * part, part);
        if (!to) return false;
        std::memcpy(to, ice.data() + k * part, part);
    }
    return braid::timeline.activate(e.seq, at);
}

static int counter(uint64_t what) {
    perf_event_attr a = {};
    a.size = sizeof a, a.type = PERF_TYPE_HARDWARE, a.config = what, a.inherit = 1, a.exclude_kernel = 1, a.exclude_hv = 1;
    return int(syscall(SYS_perf_event_open, &a, 0, -1, -1, 0));
}

static uint64_t counted(int f) {
    uint64_t n = 0;
    return f >= 0 && read(f, &n, sizeof n) == sizeof n ? n : 0;
}

// What all threads have done so far. 0 on a VM without counters.
static uint64_t cycles() {
    static const int f = counter(PERF_COUNT_HW_CPU_CYCLES);
    return counted(f);
}

static uint64_t instructions() {
    static const int f = counter(PERF_COUNT_HW_INSTRUCTIONS);
    return counted(f);
}

// Seconds that the host took from this VM's cores, all together.
static double stolen() {
    long long v[8] = {};
    if (std::FILE* f = std::fopen("/proc/stat", "r")) {
        if (fscanf(f, "cpu %lld %lld %lld %lld %lld %lld %lld %lld", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) != 8) v[7] = 0;
        std::fclose(f);
    }
    return double(v[7]) / sysconf(_SC_CLK_TCK);
}

static const std::vector<Event>& events() {
    static const std::vector<Event> all = [] {
        std::vector<Event> v;
        if (std::FILE* f = std::fopen("events", "r")) {
            for (Event e; fscanf(f, "%d %c %u %u %u %u %u %u %lf %lf", &e.tick, &e.kind, &e.channel, &e.seq, &e.session, &e.size, &e.crc, &e.reset, &e.at, &e.length) == 10;) v.push_back(e);
            std::fclose(f);
        }
        return v;
    }();
    return all;
}

static std::vector<Camera> track_of(const char* path) {
    std::vector<Camera> track;
    if (std::FILE* f = std::fopen(path, "rb")) {
        for (Camera c; std::fread((void*)&c, sizeof c, 1, f) == 1;) track.push_back(c);
        std::fclose(f);
    }
    return track;
}

static bool drawn_in_time(const Camera& c, uint8_t* rgb, int threads, float* cost) {
    alarm(PATIENCE);
    bench::Spent beside;
    const bool ok = bench::draw(c, rgb, threads, {}, cost, beside);
    alarm(0);
    return ok;
}

static bool numbers(const Camera& c) { // asked here once more, so that a sound() that lets one through is noticed
    for (const Vec& v : {c.pos, c.forward, c.right, c.up}) if (!std::isfinite(v.x + v.y + v.z)) return false;
    return std::isfinite(c.tanHalf);
}

// Every view of a track once, each for itself. It is only about the program coming through. As the worker does, it refuses a view without numbers.
// An error that begins with "a view" is the program's own fault, and line.py counts it as died.
static const char* views(const char* path, int threads) {
    static char fault[80];
    const std::vector<Camera> track = track_of(path);
    if (track.empty()) return "no views";
    std::vector<uint8_t> rgb;
    std::vector<float> cost(4096);
    int drawn = 0, refused = 0;
    for (const Event& e : events()) if (e.tick <= 0 && !arrive(e, std::floor(track[0].preciseTime()))) return "the world did not arrive";
    for (size_t i = 0; i < track.size(); ++i) {
        if (!sound(track[i])) { fprintf(stderr, "VIEW %zu refused\n", i), ++refused; continue; }
        rgb.resize(size_t(track[i].w) * track[i].h * 3);
        const bool ok = drawn_in_time(track[i], rgb.data(), threads, cost.data());
        if (!ok || !numbers(track[i])) {
            std::snprintf(fault, sizeof fault, ok ? "a view without numbers was drawn, picture %zu" : "a view was not drawn, picture %zu", i);
            return fault;
        }
        fprintf(stderr, "VIEW %zu drawn\n", i), ++drawn;
    }
    printf("{\"pictures\":%d,\"refused\":%d}\n", drawn, refused);
    fflush(stdout);
    return nullptr;
}

// Why the flight ended early, or nullptr.
static const char* fly(const char* path, const char* pictures, const char* file, int threads, double ready) {
    const std::vector<Camera> track = track_of(path);
    const int count = int(track.size()) - LEAD, wanted = atoi(pictures);
    const char* until = strchr(pictures, '-');
    const int begin = until ? wanted : 0, end = until ? atoi(until + 1) : count; // of the film
    if (count < 2 || (until ? !*file || begin < 0 || begin >= end || end > count : wanted < 1 || wanted > count)) return "no flight";
    const Camera& first = track[0];
    const double from = std::floor(first.preciseTime());
    std::vector<uint8_t> rgb(size_t(first.w) * first.h * 3), shown;
    std::vector<float> cost(4096);
    std::FILE* film = nullptr;
    if (until) {
        const std::string command = "ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s " + std::to_string(first.w) + "x" + std::to_string(first.h) + " -r " + std::to_string(RATE) +
            " -i - -vf scale=640:-2:flags=area -pix_fmt yuv420p -c:v libx264 -preset slow -crf 27 -movflags +faststart '" + file + "' >&2";
        if (!(film = popen(command.c_str(), "w"))) return "no video";
    }
    // The k-th picture lies in the k-th equal part of the flight, each time at another place in it, so that nothing that
    // comes at a steady beat, like the weather, is always met or always missed.
    std::vector<char> timed(count), drawn(count + LEAD);
    if (!film) for (int k = 0; k < wanted; ++k) {
        const int a = int(int64_t(k) * count / wanted), b = int(int64_t(k + 1) * count / wanted);
        timed[a + k * 7 % (b - a)] = 1;
    }
    for (int i = 0; i < count; ++i) if (film ? i >= begin && i < end : timed[i]) for (int j = -WARM; j <= 0; ++j) drawn[LEAD + i + j] = 1;

    kestrel::timeline.used = 0, worker_models::clear(), braid::timeline.reset(); // nothing of the flight before stays
    size_t next = 0;
    double seconds = 0, right = 0, cpu = 0;
    uint64_t spent = 0, steps = 0;
    std::vector<double> each;
    std::string marks;
    const double lost = stolen(), start = bench::seconds(CLOCK_MONOTONIC);
    for (int i = 0; i < count + LEAD; ++i) {
        for (; next < events().size() && events()[next].tick <= i; ++next)
            if (!arrive(events()[next], from)) return "the world did not arrive";
        if (!drawn[i]) continue;
        const uint64_t c = cycles(), s = instructions();
        const double w = bench::seconds(CLOCK_MONOTONIC), p = bench::seconds(CLOCK_PROCESS_CPUTIME_ID);
        if (!drawn_in_time(track[i], rgb.data(), threads, cost.data())) return "a picture failed";
        const double wall = bench::seconds(CLOCK_MONOTONIC) - w, used = bench::seconds(CLOCK_PROCESS_CPUTIME_ID) - p;
        const uint64_t went = cycles() - c, did = instructions() - s;
        fprintf(stderr, "PLAYER picture %d: %.2f s, %.1f CPU-seconds%s\n", i, wall, used, i >= LEAD && timed[i - LEAD] ? ", timed" : "");
        if (film && i >= LEAD + begin && std::fwrite(rgb.data(), 1, rgb.size(), film) != rgb.size()) return "no video";
        if (i < LEAD || !timed[i - LEAD]) continue;
        const double scale = went ? went / used / CLOCK : 1;
        seconds += wall, right += wall * scale, cpu += used, spent += went, steps += did;
        each.push_back(wall * scale);
        uint32_t mark = 2166136261u;
        for (size_t b = 0; b + 4 <= rgb.size(); b += 4) { uint32_t v; std::memcpy(&v, &rgb[b], 4); mark = (mark ^ v) * 16777619u; }
        char hex[16];
        std::snprintf(hex, sizeof hex, "%s\"%08" PRIx32 "\"", marks.empty() ? "" : ",", mark);
        marks += hex;
        if (*file) shown.insert(shown.end(), rgb.begin(), rgb.end());
    }
    const double whole = bench::seconds(CLOCK_MONOTONIC) - start;
    if (film && pclose(film)) return "no video";
    if (!shown.empty()) {
        std::FILE* f = std::fopen(file, "wb");
        const bool ok = f && std::fwrite(shown.data(), 1, shown.size(), f) == shown.size();
        if (!f || std::fclose(f) || !ok) return "no file";
    }
    printf("{\"pictures\":%zu,\"of\":%d,\"size\":[%d,%d],\"ready_s\":%.2f,\"drawing_s\":%.2f,\"stolen_s\":%.1f", each.size(), count, int(first.w), int(first.h), ready, whole, stolen() - lost);
    if (!each.empty()) {
        printf(",\"seconds\":%.4f,\"fps\":%.4f,\"raw_fps\":%.4f,\"cpu_s\":%.3f,\"cycles\":%.5g,\"instructions\":%.6g,\"marks\":[%s],\"each_ms\":[", seconds, each.size() / right, each.size() / seconds, cpu / each.size(), double(spent) / each.size(), double(steps) / each.size(), marks.c_str());
        for (size_t i = 0; i < each.size(); ++i) printf("%s%.0f", i ? "," : "", each[i] * 1e3);
        printf("]");
    }
    printf("}\n");
    fflush(stdout);
    return nullptr;
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    cycles(), instructions(); // before the first thread, so that all are counted
    signal(SIGPIPE, SIG_IGN);
    const double began = bench::seconds(CLOCK_MONOTONIC);
    const int threads = int(sysconf(_SC_NPROCESSORS_ONLN));
    if (chdir(argv[1]) || events().empty()) quit("no world");
    if (!bench::start(threads, false)) quit("the renderer did not start");
    const double ready = bench::seconds(CLOCK_MONOTONIC) - began;
    fprintf(stderr, "PLAYER ready after %.0f s\n", ready);
    // Where the towns are, for the queue: benchmark/line.py knows from this which ones a flight needs.
    for (int i = 0, body; ; ++i) {
        double m[3], half;
        if (!civcity::placeAt(i, body, m, half)) break;
        fprintf(stderr, "TOWN %s %d %.3f %.3f %.3f %.3f\n", civcity::placeName(i), body, m[0], m[1], m[2], half);
    }
    for (char line[1200]; std::fgets(line, sizeof line, stdin);) {
        char track[400] = {}, pictures[16] = {}, file[400] = {};
        if (sscanf(line, "%399s %15s %399s", track, pictures, file) < 2) quit("not a flight");
        if (const char* why = strcmp(pictures, "each") ? fly(track, pictures, file, threads, ready) : views(track, threads)) quit(why);
    }
    quit(nullptr);
}
