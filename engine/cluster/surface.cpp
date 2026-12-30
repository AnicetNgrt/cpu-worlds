// Answers `how far is the nearest surface` over the socket of contracts/frame.h, from the stand-in ground for now.
#include <poll.h>
#include <sys/stat.h>
#include <sys/un.h>
#include "wire.hpp"
namespace cw {
static CpuwAnswer nearest(const Standin& world, const CpuwAsk& q) {
  CpuwAnswer a{}; a.id = q.id; V3 p{q.pos[0], q.pos[1], q.pos[2]}; double far = length(p); if (q.planet != PELAGOS || !(far > 1 && far < 1e13)) return a;
  const double R = RADIUS[PELAGOS], below = world.height(p * (1 / far)); const bool under = far < R;  // under water the water is no surface, only its bed
  auto top = [&](V3 u) { double h = world.height(u); return R + (under ? h : std::max(0.0, h)); };
  // Slide along the ground toward the foot of the shortest line: at that point the line to p stands upright on the slope.
  V3 u = p * (1 / far), n = u; double over = far - top(u);
  for (int i = 0; i < 6; i++) {
    double e = std::clamp(std::fabs(over) * 0.05, 0.25, 2000.0), z = top(u); V3 east = unit(std::fabs(u.x) < 0.9 ? cross(V3{1, 0, 0}, u) : cross(V3{0, 1, 0}, u)), north = cross(u, east); auto slope = [&](V3 w) { return (top(unit(u + w * (e / z))) - top(unit(u - w * (e / z)))) / (2 * e); };
    n = unit(u - east * slope(east) - north * slope(north)); V3 foot = p - n * dot(p - u * z, n); V3 next = unit(foot); if (length(next - u) * z < 0.001) break; if (std::fabs(over) > 3000) break; u = unit(u + (next - u) * 0.7);
  }
  V3 foot = u * top(u), line = p - foot; double d = length(line); if (std::fabs(over) < d) d = std::fabs(over), u = p * (1 / far);  // never further than straight down
  a.kind = !under && world.height(u) < 0 ? 2 : 1; a.bed = below < 0 ? float(std::max(0.0, far - R - below)) : 0; a.distance = over < 0 ? -d : d; a.normal[0] = n.x; a.normal[1] = n.y; a.normal[2] = n.z; return a;
}
void answer_surface(const std::string& folder) {
  Standin world; std::string path = folder + "/surface"; sockaddr_un a{}; a.sun_family = AF_UNIX; if (path.size() >= sizeof a.sun_path) throw std::runtime_error("path too long"); strcpy(a.sun_path, path.c_str());
  int door = socket(AF_UNIX, SOCK_SEQPACKET, 0); unlink(path.c_str()); mode_t old = umask(0007); if (bind(door, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(door, 64)) throw std::runtime_error("cannot listen on " + path); umask(old);
  std::vector<pollfd> p{{door, POLLIN, 0}}; CpuwAsk ask[64]; CpuwAnswer answer[64];
  for (;;) {
    poll(p.data(), p.size(), -1);
    for (size_t i = p.size(); i-- > 1;) if (p[i].revents) {
      ssize_t n = recv(p[i].fd, ask, sizeof ask, MSG_DONTWAIT | MSG_TRUNC); bool good = n > 0 && size_t(n) <= sizeof ask && size_t(n) % sizeof(CpuwAsk) == 0; size_t k = good ? size_t(n) / sizeof(CpuwAsk) : 0;
      for (size_t j = 0; j < k; j++) answer[j] = nearest(world, ask[j]);
      if (!good || send(p[i].fd, answer, k * sizeof(CpuwAnswer), MSG_NOSIGNAL | MSG_DONTWAIT) < 0) { close(p[i].fd); p.erase(p.begin() + long(i)); }
    }
    if (p[0].revents) if (int s = accept(door, nullptr, nullptr); s >= 0) { if (p.size() < 200) p.push_back({s, POLLIN, 0}); else close(s); }
  }
}
}  // namespace cw
