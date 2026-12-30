// engine serve --workers FILE | engine work --listen ADDRESS | engine draw CAMERA.json PICTURE.png (or .i420)      See contracts/release.md.
// CPUW_PORT (7400), CPUW_SHM (/dev/shm/cpuw), CPUW_SCENE (places.json; default: world/places.json beside the program), CPUW_CACHE (/dev/shm)
#include <signal.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include "wire.hpp"
namespace cw {
static std::string own_folder() { char b[4096]; ssize_t n = readlink("/proc/self/exe", b, sizeof b); std::string s(b, size_t(std::max<ssize_t>(n, 0))); return s.substr(0, s.rfind('/')); }
uint64_t build_number() { static const uint64_t n = [] { uint64_t h = 0xcbf29ce484222325u; for (unsigned char c : read_file("/proc/self/exe")) h = (h ^ c) * 0x100000001b3u; return h; }(); return n; }
void World::open(Pool& pool) {
  const char *s = getenv("CPUW_SCENE"), *c = getenv("CPUW_CACHE"); std::string places = s ? s : own_folder() + "/world/places.json"; if (s || !access(places.c_str(), R_OK)) scene = read_scene(places);
  method.reset(make_method()); method->open(planet, scene, c ? c : "/dev/shm", pool);
}
static int draw(const std::string& camera, const std::string& picture) {  // the JSON has the names of CpuwCamera: planet, time, pos, rot, fov_y, world, and may set exposure
  Json j = Json::parse(read_file(camera)); Eye e{}; e.planet = uint32_t(j["planet"].num(0)); e.world = uint32_t(j["world"].num(0)); e.exposure = float(j["exposure"].num(1)); e.time = j["time"].num(0); e.fov_y = j["fov_y"].num(1); for (int i = 0; i < 3; i++) e.pos[i] = j["pos"][i].num(0); for (int i = 0; i < 4; i++) e.rot[i] = j["rot"][i].num(0);
  if (!sane(e)) throw std::runtime_error(camera + ": not a camera");
  Pool pool; World world; world.open(pool); std::vector<Rect> tiles; for (int y = 0; y < HEIGHT; y += 64) for (int x = 0; x < WIDTH; x += 64) tiles.push_back({x, y, x + 64, std::min(y + 64, HEIGHT)});
  Picture out; if (!j.has("exposure")) { Iris iris; e.exposure = iris.look(out.meter.data(), -1); world.method->draw(view_of(e), tiles, out, pool); e.exposure = iris.look(out.meter.data(), -1); }  // the eye settles first
  world.method->draw(view_of(e), tiles, out, pool); if (picture.ends_with(".i420")) { FILE* f = fopen(picture.c_str(), "wb"); if (!f || fwrite(out.y(), 1, CPUW_PIXEL_BYTES, f) != CPUW_PIXEL_BYTES || fclose(f)) throw std::runtime_error("cannot write " + picture); } else write_png(picture, out);
  return 0;
}
// Runs `job` in a child process and starts it again whenever it ends, sooner or later but at most every 0.2 s.
template <class F> int keep_alive(F job) {
  for (;;) {
    pid_t parent = getpid(), child = fork(); if (child < 0) throw std::runtime_error("fork");
    if (!child) { prctl(PR_SET_PDEATHSIG, SIGKILL); if (getppid() != parent) _exit(1); try { _exit(job()); } catch (const std::exception& e) { fprintf(stderr, "engine: %s\n", e.what()); _exit(1); } }
    int status = 0; while (waitpid(child, &status, 0) < 0 && errno == EINTR) {} fprintf(stderr, "engine: ended with status %d, starting again\n", status); usleep(200000);
  }
}
}  // namespace cw
int main(int argc, char** argv) try {
  using namespace cw; std::string what = argc > 1 ? argv[1] : ""; signal(SIGPIPE, SIG_IGN);
  if (!__builtin_cpu_supports("avx512vbmi2")) throw std::runtime_error("this CPU lacks AVX-512 VBMI2");
  if (what == "serve" && argc == 4 && std::string(argv[2]) == "--workers") return keep_alive([&] { return serve(argv[3]); });
  if (what == "work" && argc == 4 && std::string(argv[2]) == "--listen") return keep_alive([&] { return work(argv[3]); });
  if (what == "draw" && argc == 4) return draw(argv[2], argv[3]);
  fprintf(stderr, "engine serve --workers FILE | engine work --listen ADDRESS | engine draw CAMERA.json PICTURE.png\n"); return 1;
} catch (const std::exception& e) { fprintf(stderr, "engine: %s\n", e.what()); return 1; }
