// Plays the platform's side of contracts/frame.h for one flight, as fast as the engine can draw it, on one VM.
//   player ENGINE FLIGHT [VIDEO]   FLIGHT holds one CpuwCamera after another, without movers
// Shows a camera, waits for its picture, shows the next. Only that wait counts. Prints one line of JSON.
// "fps" is what 16 cores of our own would give: hosts are shared, and a VM often gets half of its cores' time or less.
// The clock that the engine's threads really got (cycles / seconds on a core) is set right to CLOCK. "raw_fps" is by the wall.
// VIDEO gets a quarter of the size in both directions, made after the last picture so it costs no speed.
#include "frame.h"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <linux/futex.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <signal.h>
#include <string>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <vector>

constexpr size_t RECORD = offsetof(CpuwCamera, movers);
constexpr int W = CPUW_WIDTH / 4, H = CPUW_HEIGHT / 4 / 2 * 2, SMALL = W * H * 3 / 2, RATE = 24;
constexpr double CLOCK = 3.83e9;  // cycles per second of a busy core on a host that nobody else uses

static double now() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec * 1e-9;
}

static std::string folder;
static pid_t engine;
[[noreturn]] static void quit(const char *why) {
  if (engine > 0) kill(-engine, SIGKILL);
  std::error_code e;
  if (!folder.empty()) std::filesystem::remove_all(folder, e);
  if (why) printf("{\"error\":\"%s\"}\n", why);
  fflush(stdout);
  _exit(why ? 1 : 0);
}

template <class T> static T *map(const std::string &path, bool make) {
  int f = open(path.c_str(), make ? O_RDWR | O_CREAT : O_RDONLY, 0600);
  if (f < 0) return nullptr;
  if (make ? ftruncate(f, sizeof(T)) != 0 : lseek(f, 0, SEEK_END) < (off_t)sizeof(T)) { close(f); return nullptr; }
  void *p = mmap(nullptr, sizeof(T), make ? PROT_READ | PROT_WRITE : PROT_READ, MAP_SHARED, f, 0);
  close(f);
  return p == MAP_FAILED ? nullptr : (T *)p;
}

static void shrink(const uint8_t *from, int width, int height, uint8_t *to) {
  for (int y = 0; y + 4 <= height; y += 4)
    for (int x = 0; x < width; x += 4) {
      unsigned sum = 8;
      for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) sum += from[(y + j) * width + x + i];
      *to++ = (uint8_t)(sum / 16);
    }
}

// Counts something in the engine and all its threads, from its start. -1 if this VM has no counters.
static int count_in(pid_t who, uint64_t what) {
  perf_event_attr a = {};
  a.size = sizeof a, a.type = PERF_TYPE_HARDWARE, a.config = what, a.inherit = 1, a.exclude_kernel = 1, a.exclude_hv = 1;
  return (int)syscall(SYS_perf_event_open, &a, who, -1, -1, 0);
}
static double read_count(int f) {
  uint64_t n = 0;
  return f >= 0 && read(f, &n, sizeof n) == sizeof n ? (double)n : 0;
}

// Seconds that the host took from this VM's cores, all together.
static double stolen() {
  long long v[8] = {};
  if (FILE *f = fopen("/proc/stat", "r")) {
    if (fscanf(f, "cpu %lld %lld %lld %lld %lld %lld %lld %lld", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) != 8) v[7] = 0;
    fclose(f);
  }
  return (double)v[7] / sysconf(_SC_CLK_TCK);
}

int main(int argc, char **argv) {
  if (argc < 3) return 2;
  FILE *in = fopen(argv[2], "rb");
  std::vector<char> track;
  for (char part[65536]; size_t n = in ? fread(part, 1, sizeof part, in) : 0;) track.insert(track.end(), part, part + n);
  const size_t count = track.size() / RECORD;
  if (count < 2) quit("no flight");

  folder = "/dev/shm/cpuw-" + std::to_string(getpid());
  std::filesystem::create_directories(folder + "/bench");
  CpuwCamera *camera = map<CpuwCamera>(folder + "/bench/camera", true);
  if (!camera) quit("no shared memory");
  const double start = now();
  int go[2];
  if (pipe(go)) quit("no pipe");
  if (!(engine = fork())) {
    char c;
    close(go[1]);
    if (read(go[0], &c, 1) != 1) _exit(127);
    close(go[0]);
    setpgid(0, 0);
    setenv("CPUW_SHM", folder.c_str(), 1);
    dup2(2, 1);
    execl(argv[1], argv[1], "serve", "--workers", "/dev/null", nullptr);
    _exit(127);
  }
  setpgid(engine, engine);
  const int cycles = count_in(engine, PERF_COUNT_HW_CPU_CYCLES), instructions = count_in(engine, PERF_COUNT_HW_INSTRUCTIONS);
  if (write(go[1], "", 1) != 1) quit("no engine");
  close(go[0]), close(go[1]);
  const double stolen_before = stolen();

  std::vector<uint8_t> small(argc > 3 ? count * SMALL : 0);
  std::vector<double> waits;
  const CpuwFrame *frame = nullptr;
  double first = 0;
  for (size_t i = 0; i < count; i++) {
    const double shown = now();
    __atomic_fetch_add(&camera->lock, 1, __ATOMIC_ACQ_REL);
    CpuwCamera next = *camera;
    memcpy(&next, track.data() + i * RECORD, RECORD);
    next.lock = camera->lock, next.number = i + 1, next.input_ns = (uint64_t)(shown * 1e9);
    *camera = next;
    __atomic_fetch_add(&camera->lock, 1, __ATOMIC_RELEASE);
    syscall(SYS_futex, &camera->lock, FUTEX_WAKE, 1 << 30, nullptr, nullptr, 0);
    const CpuwSlot *slot = nullptr;
    for (int turn = 0; !slot; turn++) {
      if (!frame) frame = map<CpuwFrame>(folder + "/bench/frame", false);
      if (uint64_t n = frame ? __atomic_load_n(&frame->newest, __ATOMIC_ACQUIRE) : 0)
        if (auto &s = frame->slot[n % CPUW_SLOTS]; __atomic_load_n(&s.number, __ATOMIC_ACQUIRE) == n && s.camera == i + 1) slot = &s;
      if (slot) break;
      usleep(50);
      if (turn % 1000 == 999) {
        if (waitpid(engine, nullptr, WNOHANG)) engine = 0, quit("the engine ended");
        if (now() - shown > (i ? 60 : 300)) quit("no picture");
      }
    }
    const double wait = now() - shown;
    if (i) waits.push_back(wait);
    else first = now() - start;
    if (!small.empty()) {
      uint8_t *to = &small[i * SMALL];
      const uint8_t *from = slot->pixels;
      shrink(from, CPUW_WIDTH, CPUW_HEIGHT, to);
      from += CPUW_WIDTH * CPUW_HEIGHT;
      shrink(from, CPUW_WIDTH / 2, CPUW_HEIGHT / 2, to + W * H);
      shrink(from + CPUW_WIDTH * CPUW_HEIGHT / 4, CPUW_WIDTH / 2, CPUW_HEIGHT / 2, to + W * H * 5 / 4);
    }
  }
  const double lost = stolen() - stolen_before;
  kill(-engine, SIGKILL);
  rusage used = {};
  wait4(engine, nullptr, 0, &used);
  engine = 0;
  const double cpu = used.ru_utime.tv_sec + used.ru_stime.tv_sec + (used.ru_utime.tv_usec + used.ru_stime.tv_usec) * 1e-6;

  const double drawn = now();
  if (!small.empty()) {
    signal(SIGPIPE, SIG_IGN);
    std::string command = "ffmpeg -v error -y -f rawvideo -pix_fmt yuv420p -s " + std::to_string(W) + "x" + std::to_string(H) + " -r " + std::to_string(RATE) +
                          " -i - -c:v libx264 -preset veryfast -crf 27 -color_range tv -colorspace bt709 -movflags +faststart '" + argv[3] + "' >&2";
    FILE *out = popen(command.c_str(), "w");
    if (!out || fwrite(small.data(), 1, small.size(), out) != small.size() || pclose(out)) quit("no video");
  }

  double sum = 0;
  for (double w : waits) sum += w;
  const double cycled = read_count(cycles), scale = cycled > 0 && cpu > 0 ? cycled / cpu / CLOCK : 1;
  for (double &w : waits) w *= scale;
  printf("{\"pictures\":%zu,\"seconds\":%.4f,\"fps\":%.3f,\"raw_fps\":%.3f,\"first_s\":%.3f,\"cpu_s\":%.4f,\"video_s\":%.3f,\"stolen_s\":%.2f,\"cycles\":%.5g,\"instructions\":%.5g,\"each_s\":[", waits.size(), sum, waits.size() / sum / scale, waits.size() / sum, first, cpu / count, now() - drawn, lost, cycled / count, read_count(instructions) / count);
  for (size_t i = 0; i < waits.size(); i += RATE) { // pictures per second in each second of the flight
    double part = 0;
    size_t n = std::min<size_t>(RATE, waits.size() - i);
    for (size_t j = 0; j < n; j++) part += waits[i + j];
    printf("%s%.1f", i ? "," : "", n / part);
  }
  std::sort(waits.begin(), waits.end());
  printf("],\"middle_ms\":%.2f,\"worst_ms\":%.2f}\n", waits[waits.size() / 2] * 1e3, waits.back() * 1e3);
  quit(nullptr);
}
