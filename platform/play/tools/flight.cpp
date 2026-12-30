// Prints the exact cameras of a fixed flight, one line for each picture, so that any program in any language can replay it.
// flight <file.json> [pictures per second, 24] [surface socket of a running engine]
// number time planet x y z qx qy qz qw fov_y      as in CpuwCamera. Without an engine the ground is a bare sphere.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "../vec.h"
using namespace play;
int main(int argc, char** argv) try {
  if (argc < 2) { fprintf(stderr, "flight <file.json> [pictures per second] [surface socket]\n"); return 2; }
  Planets all = load_planets(std::filesystem::path(argv[1]).parent_path() / "../planets.json"); Flight f = load_flight(argv[1], all);
  double rate = argc > 2 ? atof(argv[2]) : 24; if (!(rate > 0)) throw std::runtime_error("pictures per second must be above 0");
  if (argc > 3) {
    int s = socket(AF_UNIX, SOCK_SEQPACKET, 0); sockaddr_un a{}; a.sun_family = AF_UNIX; strncpy(a.sun_path, argv[3], sizeof a.sun_path - 1);
    if (s < 0 || connect(s, reinterpret_cast<sockaddr*>(&a), sizeof a)) throw std::runtime_error(std::string("no engine at ") + argv[3]);
    f.settle(all, [&](std::span<const CpuwAsk> q, std::span<CpuwAnswer> out) {
      for (size_t i = 0; i < q.size(); i += 64) {
        size_t n = std::min<size_t>(64, q.size() - i);
        if (send(s, &q[i], n * sizeof q[0], 0) < 0 || recv(s, &out[i], n * sizeof out[0], 0) != ssize_t(n * sizeof out[0])) throw std::runtime_error("the engine stopped answering");
      }
    });
    close(s);
  }
  for (long i = 0; double(i) / rate <= f.seconds; i++) {
    View v = f.at(double(i) / rate);
    printf("%ld %.17g %d %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n", i, v.time, v.planet, v.pos.x, v.pos.y, v.pos.z, v.rot.x, v.rot.y, v.rot.z, v.rot.w, v.fov_y);
  }
} catch (std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
