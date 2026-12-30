// Stands in for the platform: moves a camera, takes every finished picture, checks it, measures. One JSON line at the end.
// meter [--player NAME] [--fps 24] [--seconds 10] [--skip 2] [--flight NAME | --turn DEGREES_PER_SECOND | --still] [--min N] [--max N] [--heatmap] [--check] [--save FILE.i420 (and its camera, FILE.i420.json)] [--each]
#include <linux/futex.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <algorithm>
#include "../test/flights.hpp"
#include "burn.hpp"
#include "wire.hpp"
using namespace cw;
static void set_rotation(CpuwCamera& c, const Camera& a) {
  V3 X = a.right, Y = a.up, Z = a.back; double t = X.x + Y.y + Z.z, *q = c.rot;
  if (t > 0) { double s = std::sqrt(t + 1) * 2; q[3] = s / 4; q[0] = (Y.z - Z.y) / s; q[1] = (Z.x - X.z) / s; q[2] = (X.y - Y.x) / s; }
  else if (X.x > Y.y && X.x > Z.z) { double s = std::sqrt(1 + X.x - Y.y - Z.z) * 2; q[3] = (Y.z - Z.y) / s; q[0] = s / 4; q[1] = (Y.x + X.y) / s; q[2] = (Z.x + X.z) / s; }
  else if (Y.y > Z.z) { double s = std::sqrt(1 + Y.y - X.x - Z.z) * 2; q[3] = (Z.x - X.z) / s; q[0] = (Y.x + X.y) / s; q[1] = s / 4; q[2] = (Z.y + Y.z) / s; }
  else { double s = std::sqrt(1 + Z.z - X.x - Y.y) * 2; q[3] = (X.y - Y.x) / s; q[0] = (Z.x + X.z) / s; q[1] = (Z.y + Y.z) / s; q[2] = s / 4; }
}
template <class T> std::atomic_ref<T> atom(T& x) { return std::atomic_ref<T>(x); }
int main(int argc, char** argv) try {
  std::string player = "meter", flight = "low-fast", save; double fps = 24, seconds = 10, skip = 2, spin = 0; bool still = false, check = false, heatmap = false, each = false; uint32_t low = 0, high = 0;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i]; auto next = [&] { if (++i >= argc) throw std::runtime_error(a + " needs a value"); return std::string(argv[i]); };
    if (a == "--player") player = next(); else if (a == "--fps") fps = std::stod(next()); else if (a == "--seconds") seconds = std::stod(next()); else if (a == "--skip") skip = std::stod(next()); else if (a == "--flight") flight = next(); else if (a == "--turn") spin = std::stod(next()); else if (a == "--still") still = true;
    else if (a == "--min") low = uint32_t(std::stoi(next())); else if (a == "--max") high = uint32_t(std::stoi(next())); else if (a == "--heatmap") heatmap = true; else if (a == "--check") check = true; else if (a == "--save") save = next(); else if (a == "--each") each = true; else throw std::runtime_error("unknown " + a);
  }
  const Flight* f = nullptr; for (auto& x : FLIGHTS) if (flight == x.name) f = &x; if (!f) throw std::runtime_error("no such flight");
  std::string folder = shared_folder() + "/" + player; mkdir(shared_folder().c_str(), 0770); mkdir(folder.c_str(), 0770);
  int cf = open((folder + "/camera").c_str(), O_RDWR | O_CREAT, 0660); if (cf < 0 || ftruncate(cf, sizeof(CpuwCamera))) throw std::runtime_error("camera"); auto* cam = static_cast<CpuwCamera*>(mmap(nullptr, sizeof(CpuwCamera), PROT_READ | PROT_WRITE, MAP_SHARED, cf, 0));
  Standin world; std::atomic<bool> stop{false}; double begin = now_s(), f_end = f->keys.back().t; uint64_t number = cam->magic ? cam->number : 0;
  std::thread mover([&] {
    double due = now_s();
    while (!stop) {
      double hour, t = std::fmod(now_s() - begin, f_end * 2); t = still || spin != 0 ? f_end * 0.4 : t > f_end ? 2 * f_end - t : t; Camera a = camera_at(*f, t, world, hour);
      if (spin != 0) { double w = (now_s() - begin) * spin * M_PI / 180; V3 u = unit(a.at); auto turn = [&](V3 v) { return v * std::cos(w) + cross(u, v) * std::sin(w) + u * (dot(u, v) * (1 - std::cos(w))); }; a.right = turn(a.right); a.up = turn(a.up); a.back = turn(a.back); }
      uint32_t l = atom(cam->lock).fetch_add(1) + 1; std::atomic_thread_fence(std::memory_order_seq_cst); cam->magic = CPUW_CAMERA_MAGIC; cam->version = CPUW_CAMERA_VERSION; cam->planet = PELAGOS; cam->number = ++number; cam->input_ns = now_ns(); cam->time = hour * 3600 + double(number) * 0.001; cam->pos[0] = a.at.x; cam->pos[1] = a.at.y; cam->pos[2] = a.at.z; set_rotation(*cam, a); cam->fov_y = a.fov_y; cam->world = 1; cam->heatmap = heatmap; cam->min_vms = low; cam->max_vms = high; cam->mover_count = 0;
      atom(cam->lock).store(l + 1); syscall(SYS_futex, &cam->lock, FUTEX_WAKE, 1 << 30, nullptr, nullptr, 0);
      due += 1 / fps; double wait = due - now_s(); if (wait > 0) usleep(useconds_t(wait * 1e6)); else due = now_s();
    }
  });
  CpuwFrame* frame = nullptr; while (!frame && now_s() - begin < 20) { int ff = open((folder + "/frame").c_str(), O_RDONLY); struct stat s; if (ff >= 0 && !fstat(ff, &s) && s.st_size == off_t(sizeof(CpuwFrame))) frame = static_cast<CpuwFrame*>(mmap(nullptr, sizeof(CpuwFrame), PROT_READ, MAP_SHARED, ff, 0)); else usleep(20000); if (ff >= 0) close(ff); } if (!frame) throw std::runtime_error("the engine made no frame");
  std::vector<double> gaps, delays, cpus, fresh; std::vector<uint8_t> copy(CPUW_PIXEL_BYTES), row(WIDTH); uint64_t seen = atom(frame->newest).load(), missed = 0, wrong = 0; double last = 0, from = 0, end = 0, vms = 0, time_of = 0; int pictures = 0;
  while (now_s() - begin < seconds + skip) {
    uint32_t w = atom(frame->wake).load(); uint64_t newest = atom(frame->newest).load(); if (newest <= seen) { timespec t{0, 100000000}; syscall(SYS_futex, &frame->wake, FUTEX_WAIT, w, &t, nullptr, 0); continue; }
    if (newest - seen > 3) missed += newest - seen - 3, seen = newest - 3;
    for (uint64_t n = seen + 1; n <= newest; n++) {
      const CpuwSlot& s = frame->slot[n % CPUW_SLOTS]; memcpy(copy.data(), s.pixels, CPUW_PIXEL_BYTES); double time = s.time, done = double(s.done_ns) * 1e-9, input = double(s.input_ns) * 1e-9, cpu = 0; for (float c : s.cpu_s) cpu += c; uint32_t used = s.vms; std::atomic_thread_fence(std::memory_order_seq_cst);
      if (atom(const_cast<uint64_t&>(s.number)).load() != n) { missed++; continue; }
      time_of = time;
      if (check) { bool good = true; for (int y = 0; y < HEIGHT && good; y++) { burn_row(time, y, 0, WIDTH, row.data()); good = !memcmp(row.data(), &copy[size_t(y * WIDTH)], WIDTH); } for (int y = 0; y < HEIGHT / 2 && good; y++) { memset(row.data(), burn_tint(time, y), WIDTH / 2); good = !memcmp(row.data(), &copy[size_t(WIDTH * HEIGHT + y * WIDTH / 2)], WIDTH / 2); } wrong += !good; }
      if (each) fprintf(stderr, "%.4f gap %.1f delay %.1f cpu %.3f vms %u\n", done - begin, last > 0 ? (done - last) * 1000 : 0, (done - input) * 1000, cpu, used);
      if (done - begin > skip) { if (from > 0) gaps.push_back(done - last), pictures++, cpus.push_back(cpu), vms += used; else from = done; delays.push_back(done - input); end = done; } last = done;
    }
    seen = newest;
  }
  stop = true; mover.join(); if (!save.empty()) { FILE* o = fopen(save.c_str(), "wb"); if (o) fwrite(copy.data(), 1, copy.size(), o), fclose(o);
    o = fopen((save + ".json").c_str(), "w"); if (o) fprintf(o, "{\"planet\":0,\"world\":1,\"time\":%.17g,\"fov_y\":%.17g,\"pos\":[%.17g,%.17g,%.17g],\"rot\":[%.17g,%.17g,%.17g,%.17g]}\n", time_of, cam->fov_y, cam->pos[0], cam->pos[1], cam->pos[2], cam->rot[0], cam->rot[1], cam->rot[2], cam->rot[3]), fclose(o);  // right for a resting camera
  }
  if (gaps.empty()) throw std::runtime_error("no pictures"); gaps.push_back(now_s() - last); std::sort(gaps.begin(), gaps.end()); std::sort(delays.begin(), delays.end()); std::sort(cpus.begin(), cpus.end()); double cpu = 0; for (double c : cpus) cpu += c; auto at = [](auto& v, double q) { return v[std::min(v.size() - 1, size_t(q * double(v.size())))] * 1000; };
  printf("{\"asked_fps\":%.0f,\"fps\":%.1f,\"longest_gap_ms\":%.1f,\"gap_99_ms\":%.1f,\"delay_ms\":%.1f,\"delay_99_ms\":%.1f,\"vms\":%.1f,\"cpu_s_per_picture\":%.3f,\"cpu_s_per_s\":%.1f,\"pictures\":%d,\"not_read_in_time\":%lu,\"wrong\":%lu}\n", fps, pictures / (end - from), gaps.back() * 1000, at(gaps, 0.99), at(delays, 0.5), at(delays, 0.99), vms / pictures, cpu / pictures, cpu / (end - from), pictures, missed, wrong);
  return wrong ? 1 : 0;
} catch (const std::exception& e) { fprintf(stderr, "meter: %s\n", e.what()); return 1; }
