// engine work: draws the tiles it is told to and sends each one the moment it is finished.
#include <poll.h>
#include <sys/eventfd.h>
#include <deque>
#include "wire.hpp"
namespace cw {
namespace {
struct Client { Link link; std::mutex m; bool alive = true; };
struct Task { std::shared_ptr<Client> to; Job job; std::vector<Rect> tiles; };
struct Worker {
  std::mutex m; std::condition_variable more; std::deque<Task> urgent, normal; int wake = eventfd(0, EFD_NONBLOCK);
  float taken() {  // over about the last second
    static double then = 0, all0 = 0, gone0 = 0; static float share = 0; double now = now_s(); if (now - then < 1) return share;
    double v[8] = {}, all = 0; if (FILE* f = fopen("/proc/stat", "r")) { if (fscanf(f, "cpu %lf %lf %lf %lf %lf %lf %lf %lf", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) < 8) v[7] = 0; fclose(f); }
    for (double x : v) all += x; if (then > 0 && all > all0) share = float((v[7] - gone0) / (all - all0)); then = now; all0 = all; gone0 = v[7]; return share;
  }
  void nudge() { uint64_t one = 1; if (::write(wake, &one, 8) < 0) {} }
  void send(Client& c, uint32_t type, const void* a, size_t na, const void* b, size_t nb) { std::lock_guard l(c.m); if (!c.alive) return; if (!c.link.say(type, a, na, b, nb)) c.alive = false; if (!c.alive || !c.link.out.empty()) nudge(); }
  bool hear(const std::shared_ptr<Client>& c, uint32_t type, const uint8_t* data, size_t size) {
    Mark mark; if (type == PING) { if (!take(mark, data, size)) return false; Pong p{mark.value, taken(), 0}; return c->link.say(PONG, &p, sizeof p); }
    if (type == DROP) {
      if (!take(mark, data, size)) return false; size_t gone = 0; { std::lock_guard l(m); for (auto* q : {&urgent, &normal}) gone += std::erase_if(*q, [&](const Task& t) { return t.to == c && t.job.batch == mark.value; }); }
      Done d{}; d.batch = mark.value; return !gone || c->link.say(DONE, &d, sizeof d);  // not started: say so, with no tiles
    }
    Task t; t.to = c; if (type != JOB || !take(t.job, data, size) || !sane(t.job.eye) || t.job.count == 0 || t.job.count > 4096 || size != sizeof(Job) + t.job.count * sizeof(Box)) return false;
    for (uint32_t i = 0; i < t.job.count; i++) {
      Box b; memcpy(&b, data + sizeof(Job) + i * sizeof b, sizeof b); int w = b.x1 - b.x0, h = b.y1 - b.y0; if (b.x1 > WIDTH || b.y1 > HEIGHT || w < 32 || w > 64 || w % 32 || h < 2 || h > 64 || b.x0 % 32 || b.y0 % 32 || h % 2) return false;
      t.tiles.push_back({b.x0, b.y0, b.x1, b.y1});
    }
    { std::lock_guard l(m); (t.job.urgent ? urgent : normal).push_back(std::move(t)); } more.notify_one(); return true;
  }
  void draw_forever(World& world, Pool& pool) {
    Picture picture; std::vector<int> index(size_t(WIDTH / 32 * (HEIGHT / 32 + 1)));
    for (;;) {
      Task t; { std::unique_lock l(m); more.wait(l, [&] { return !urgent.empty() || !normal.empty(); }); auto& q = urgent.empty() ? normal : urgent; t = std::move(q.front()); q.pop_front(); }
      { std::lock_guard l(t.to->m); if (!t.to->alive) continue; }
      const size_t n = t.tiles.size(); auto spot = [](Rect r) { return size_t(r.y0 / 32 * (WIDTH / 32) + r.x0 / 32); }; for (size_t i = 0; i < n; i++) index[spot(t.tiles[i])] = int(i);  // stale entries are checked against the tile itself
      std::vector<std::atomic<char>> sent(n); std::vector<std::atomic<float>> cost(n);
      auto post = [&](size_t i) { if (sent[i].exchange(1)) return; uint8_t packed[PACKED]; size_t size = pack_tile(picture.bytes.data(), t.tiles[i], packed); Drawn d{t.job.batch, uint32_t(i), 0, {}}; each_meter(t.tiles[i], [&](int k, size_t c) { d.meter[k] = picture.meter[c]; }); send(*t.to, TILE, &d, sizeof d, packed, size); };
      picture.done = [&](Rect r) {  // may be more or less than one of our tiles
        float spent = float(double(__rdtsc() - Pool::job_since) * tick_seconds() / (r.x1 - r.x0) / (r.y1 - r.y0)); Pool::job_since = __rdtsc();
        for (int y = r.y0 & ~31; y < r.y1; y += 32) for (int x = r.x0 & ~31; x < r.x1; x += 32) {
          size_t i = size_t(index[spot({x, y, 0, 0})]); if (i >= n) continue; const Rect& q = t.tiles[i]; if (q.x0 != x || q.y0 != y) continue;
          int w = std::min(r.x1, q.x1) - std::max(r.x0, q.x0), h = std::min(r.y1, q.y1) - std::max(r.y0, q.y0); if (w > 0 && h > 0) cost[i] += spent * float(w * h); if (r.x0 <= q.x0 && r.y0 <= q.y0 && r.x1 >= q.x1 && r.y1 >= q.y1) post(i);
        }
      };
      double from = now_s(); world.method->draw(view_of(t.job.eye), t.tiles, picture, pool); double took = now_s() - from; picture.done = nullptr;
      for (size_t i = 0; i < n; i++) post(i);
      Done d{t.job.batch, {}, float(took), uint32_t(n)}; auto stages = pool.take_seconds(); double all = 0, known = 0; for (int s = 0; s < STAGES; s++) d.cpu_s[s] = float(stages[size_t(s)]), all += stages[size_t(s)];
      for (auto& c : cost) known += c; std::vector<float> each(n); for (size_t i = 0; i < n; i++) each[i] = cost[i] + float(std::max(0.0, all - known) / double(n));  // the rest belongs to no single tile
      send(*t.to, DONE, &d, sizeof d, each.data(), n * sizeof(float));
    }
  }
};
}  // namespace
int work(const std::string& listen_on) {
  // Drawing threads give way to everything else at once, or a finished tile waits milliseconds for a core before it can leave. Threads inherit this from the
  // one that makes them, and nobody may go back, so a helper makes the pool.
  std::unique_ptr<Pool> threads; std::thread([&] { sched_param zero{}; sched_setscheduler(0, SCHED_IDLE, &zero); threads = std::make_unique<Pool>(); }).join(); Pool& pool = *threads; tick_seconds(); World world; world.open(pool); pool.take_seconds(); Worker w;
  sockaddr_in a = address(listen_on); int door = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0), one = 1; setsockopt(door, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  if (bind(door, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(door, 16)) throw std::runtime_error("cannot listen on " + listen_on + ": " + strerror(errno));
  std::thread([&] { w.draw_forever(world, pool); }).detach();
  std::vector<std::shared_ptr<Client>> clients; std::vector<pollfd> p;
  for (;;) {
    p.assign({{door, POLLIN, 0}, {w.wake, POLLIN, 0}}); for (auto& c : clients) { std::lock_guard l(c->m); p.push_back({c->link.fd, short(POLLIN | (c->link.out.empty() ? 0 : POLLOUT)), 0}); }
    if (poll(p.data(), p.size(), -1) < 0 && errno != EINTR) throw std::runtime_error("poll");
    uint64_t n; if (p[1].revents && ::read(w.wake, &n, 8) < 0) {}
    for (size_t i = 0; i < clients.size(); i++) {
      auto& c = clients[i]; std::lock_guard l(c->m); if (p[i + 2].revents & POLLOUT) c->alive &= c->link.flush();
      if (c->alive && p[i + 2].revents & (POLLIN | POLLHUP | POLLERR)) c->alive = c->link.hear([&](uint32_t type, const uint8_t* d, size_t s) { return w.hear(c, type, d, s); });
      if (!c->alive) c->link.close();
    }
    std::erase_if(clients, [](auto& c) { std::lock_guard l(c->m); return !c->alive; });
    if (p[0].revents) if (int s = accept(door, nullptr, nullptr); s >= 0) {
      if (clients.size() >= 32) { close(s); continue; }
      auto c = std::make_shared<Client>(); c->link.open(s); Hello h{build_number(), WIRE_VERSION, uint32_t(pool.size()), uint32_t(world.method->square()), 0}; c->alive = c->link.say(HELLO, &h, sizeof h); clients.push_back(c);
    }
  }
}
}  // namespace cw
