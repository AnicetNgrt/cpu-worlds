// engine serve: watches the cameras, gives tiles to the VMs, joins what comes back, writes finished pictures. One thread does all of it.
#include <dirent.h>
#include <linux/futex.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <deque>
#include "split.hpp"
#include "wire.hpp"
namespace cw {
namespace {
constexpr double NEAR = 0.002;       // seconds. VMs further away than this only help when there are no others
constexpr size_t FLYING = 4;         // most pictures drawn at the same time
template <class T> std::atomic_ref<T> atom(T& x) { return std::atomic_ref<T>(x); }

struct Shot {  // a picture being drawn
  uint64_t number = 0, camera = 0, input_ns = 0; Eye eye{}; Camera view; bool heatmap = false; double start = 0, total = 0, again = 0; bool orphans = false; int left = 0, vms = 0;
  std::vector<Tiled> tiles; std::vector<char> have; std::vector<uint64_t> latest; std::vector<uint8_t> copies, pixels; std::vector<int> owner; std::vector<float> meter = std::vector<float>(METERS, -1e10f); bool blind = false;  // number counts beginnings. latest: newest batch that holds the tile. blind: only measures the light, never shown
};
struct Batch { uint64_t id; std::shared_ptr<Shot> shot; std::vector<int> tiles; std::vector<char> got, used; double work, plain, due; bool extra; int player; };  // work: predicted seconds on that VM. plain: when its answer is computed to be here. due: when it is really expected
struct Remote {
  std::string host; Link link; bool wanted = true, connecting = false, ready = false; int cores = 8, player = -1, falls = 0; double speed = 1, busy = 0.8, trip = 0.001, retry = 0, heard = 0, free_at = 0, rest_until = 0, lag = 0.001, sway = 0.001, taken = 0; std::deque<Batch> batches; uint32_t events = 0;  // lag, sway: how much later than computed its answers usually are, and how much that varies
  double power() const { return speed * busy * cores; }                 // predicted CPU-seconds it does per second
  bool usable(double now) const { return ready && now >= rest_until; }
};
struct Watched {  // the camera in shared memory, and a thread that wakes the loop when it changes
  const CpuwCamera* camera; int wake; mutable bool told = false; std::atomic<bool> stop{false}; std::thread thread;
  Watched(const CpuwCamera* c, int w) : camera(c), wake(w), thread([this] { run(); }) {}
  void run() {
    uint32_t seen = 0; auto* lock = const_cast<uint32_t*>(&camera->lock);
    while (!stop) { uint32_t v = atom(*lock).load(); if (v != seen) { seen = v; uint64_t one = 1; if (!(v & 1) && ::write(wake, &one, 8) < 0) {} continue; } timespec t{0, 50000000}; syscall(SYS_futex, lock, FUTEX_WAIT, v, &t, nullptr, 0); }
  }
  ~Watched() { stop = true; thread.join(); munmap(const_cast<CpuwCamera*>(camera), sizeof(CpuwCamera)); }
  bool read(CpuwCamera& to) const {  // everything but the movers, which no method draws yet
    auto* lock = const_cast<uint32_t*>(&camera->lock);
    for (int i = 0; i < 100; i++) { uint32_t a = atom(*lock).load(std::memory_order_acquire); if (a & 1) continue; memcpy(&to, camera, offsetof(CpuwCamera, movers)); std::atomic_thread_fence(std::memory_order_acquire); if (atom(*lock).load() == a) { if (to.magic == CPUW_CAMERA_MAGIC && to.version == CPUW_CAMERA_VERSION) return true; if (to.magic && !told) told = true, fprintf(stderr, "engine: the camera has another layout than contracts/frame.h: magic %x version %u\n", to.magic, to.version); return false; } }
    return false;
  }
};
struct Player {
  std::string name; std::unique_ptr<Watched> watched; CpuwFrame* frame = nullptr; Regions regions; std::deque<std::shared_ptr<Shot>> flying; std::vector<std::vector<uint8_t>> spare;
  Cells cost = Cells(GRID, 1.f / GRID), shown = Cells(GRID, 0.f), tint_u = Cells(GRID, 128.f), tint_v = Cells(GRID, 128.f); Camera seen_by; uint64_t learned = 0, begun = 0, shown_last = 0, camera = 0; Iris iris; float exposure = 1; bool settled = false; Eye last{}; double light_time = 0; int lessons = 0; float brightest = 0;
  double arrived = 0, interval = 1 / 60.0, few_since = 0, last_done = 0; int vms = 1; double cpu_s[STAGES] = {};
  int pictures = 0, extra = 0, lost = 0; double off = 0; int offs = 0; double gap = 0, useful = 0, spent = 0, delay = 0;  // since the last report
  ~Player() { if (frame) munmap(frame, sizeof(CpuwFrame)); }
};

struct Server {
  std::string list, folder = shared_folder(); int poll = epoll_create1(0), wake = eventfd(0, EFD_NONBLOCK); std::vector<std::unique_ptr<Remote>> vms; std::vector<std::unique_ptr<Player>> players; uint64_t batches = 0; int square = 64; struct stat known{}; double now = now_s();

  // VMs: the list, connections, messages
  void read_list() {
    struct stat s; if (stat(list.c_str(), &s)) return; if (s.st_mtim.tv_sec == known.st_mtim.tv_sec && s.st_mtim.tv_nsec == known.st_mtim.tv_nsec && s.st_ino == known.st_ino && s.st_size == known.st_size) return;
    known = s; std::string text = read_file(list), word; std::vector<std::string> hosts; for (char c : text + "\n") if (isspace(static_cast<unsigned char>(c))) { if (!word.empty()) hosts.push_back(word); word.clear(); } else word += c;
    for (auto& v : vms) if (v) v->wanted = std::find(hosts.begin(), hosts.end(), v->host) != hosts.end();
    for (auto& h : hosts) {
      if (std::any_of(vms.begin(), vms.end(), [&](auto& v) { return v && v->host == h; })) continue;
      try { address(h); } catch (const std::exception& e) { fprintf(stderr, "engine: %s\n", e.what()); continue; }
      auto v = std::make_unique<Remote>(); v->host = h; auto hole = std::find(vms.begin(), vms.end(), nullptr); if (hole != vms.end()) *hole = std::move(v); else vms.push_back(std::move(v));
    }
  }
  void listen_to(size_t i) { Remote& v = *vms[i]; uint32_t e = EPOLLIN | (v.connecting || !v.link.out.empty() ? uint32_t(EPOLLOUT) : 0); if (e == v.events) return; epoll_event ev{e, {.u64 = i + 1}}; epoll_ctl(poll, v.events ? EPOLL_CTL_MOD : EPOLL_CTL_ADD, v.link.fd, &ev); v.events = e; }
  void fall(size_t i, const char* why) {  // the connection is gone; its tiles are given to others by catch_up
    Remote& v = *vms[i]; if (v.ready) { fprintf(stderr, "engine: lost %s: %s\n", v.host.c_str(), why); if (v.player >= 0 && players[size_t(v.player)]) players[size_t(v.player)]->lost++; v.falls = std::min(v.falls + 1, 4); }
    v.link.close(); v.events = 0; v.ready = v.connecting = false; for (auto& b : v.batches) b.shot->orphans = true; v.batches.clear(); v.retry = now + 0.1 * (1 << v.falls); v.player = -1;
  }
  void connect_to(size_t i) {
    Remote& v = *vms[i]; sockaddr_in a = address(v.host); int s = socket(AF_INET, SOCK_STREAM, 0); v.link.open(s); v.heard = now; v.trip = 1; v.connecting = true;
    if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof a) && errno != EINPROGRESS) { fall(i, "connect"); return; } listen_to(i);
  }
  void say(size_t i, uint32_t type, const void* a, size_t na, const void* b = nullptr, size_t nb = 0) { if (!vms[i]->ready) return; if (!vms[i]->link.say(type, a, na, b, nb)) fall(i, "cannot send"); else listen_to(i); }
  bool hear(size_t i, uint32_t type, const uint8_t* data, size_t size) {  // false: this makes no sense, drop the connection
    Remote& v = *vms[i];
    if (type == HELLO) { Hello h; if (v.ready || size != sizeof h || !take(h, data, size) || h.version != WIRE_VERSION || h.build != build_number() || h.cores < 1 || h.cores > 1024 || (h.square != 32 && h.square != 64)) return false; v.cores = int(h.cores); square = int(h.square); v.ready = true; v.speed = 1; v.busy = 0.8; v.free_at = now; ping(i); return true; }
    if (!v.ready) return false; Pong pong; if (type == PONG) { if (size != sizeof pong || !take(pong, data, size) || !(pong.taken >= 0 && pong.taken <= 1)) return false; v.taken = pong.taken; double t = now_s() - double(pong.value) * 1e-9; v.trip = std::clamp(std::min(v.trip * 1.0005, t), 1e-5, 1.0); return true; }
    Drawn d; if (!take(d, data, size)) return false; auto b = std::find_if(v.batches.begin(), v.batches.end(), [&](const Batch& x) { return x.id == d.batch; }); if (b == v.batches.end()) return d.batch <= batches;  // its player has left
    if (type == TILE) {
      if (d.index >= b->tiles.size() || b->got[d.index]) return false; b->got[d.index] = 1; Shot& s = *b->shot; size_t t = size_t(b->tiles[d.index]); if (s.have[t]) return true;
      if (!unpack_tile(data + sizeof d, size - sizeof d, s.pixels.data(), s.tiles[t].at)) return false; s.have[t] = 1; each_meter(s.tiles[t].at, [&](int k, size_t c) { if (d.meter[k] > -1e3f && d.meter[k] < 1e3f) s.meter[c] = d.meter[k]; }); s.left--; b->used[d.index] = 1; return true;
    }
    Done e; if (type != DONE || !take(e, data, size) || (e.count != b->tiles.size() && e.count) || size != sizeof e + e.count * sizeof(float)) return false;
    std::vector<float> cost(e.count); if (e.count) memcpy(cost.data(), data + sizeof e, e.count * sizeof(float)); for (float c : cost) if (!(c >= 0 && c < 100)) return false; for (float c : e.cpu_s) if (!(c >= 0 && c < 1e4)) return false;
    if (!(e.draw_s >= 0 && e.draw_s < 1e4)) return false; if (e.count) learn(v, *b, e, cost); v.batches.erase(b); double rest = 0; for (auto& x : v.batches) rest += x.work; v.free_at = now + rest; if (v.falls && now > v.rest_until + 10) v.falls = 0; return true;
  }
  void learn(Remote& v, Batch& b, const Done& e, const std::vector<float>& cost) {
    Player& p = *players[size_t(b.player)]; Shot& s = *b.shot; double raw = 0, expected = 0; for (int i = 0; i < STAGES; i++) p.cpu_s[i] += e.cpu_s[i], p.spent += e.cpu_s[i];
    for (size_t i = 0; i < cost.size(); i++) { raw += cost[i]; expected += s.tiles[size_t(b.tiles[i])].cost; if (b.used[i]) p.useful += cost[i]; }
    const double after = std::clamp(now - b.plain, 0.0, 0.1); v.sway += (std::fabs(after - v.lag) - v.sway) * 0.1; v.lag += (after - v.lag) * 0.1;
    if (!b.extra) p.off += now - b.due, p.offs++;
    if (!b.extra && raw > 1e-6) { v.busy += (std::clamp(raw / (v.cores * std::max(1e-6, double(e.draw_s))), 0.1, 1.0) - v.busy) * 0.1; if (p.lessons > 3) v.speed *= std::pow(std::clamp(expected / raw / v.speed, 0.3, 3.0), 0.05); }
    if (s.number < p.learned) return; if (s.number > p.learned) { p.cost = turn(p.cost, p.seen_by, s.view); p.shown = turn(p.shown, p.seen_by, s.view); p.seen_by = s.view; p.lessons++; }
    const bool moved = raw * v.speed > 1.6 * expected || raw * v.speed < 0.6 * expected;  // the view changed. A single costly tile is more often a core the host took away for a moment
    for (size_t i = 0; i < cost.size(); i++) {
      const Rect r = s.tiles[size_t(b.tiles[i])].at; float sum = 1e-9f, is = float(cost[i] * v.speed); int n = 0; each_cell(r, [&](int c) { sum += p.cost[size_t(c)]; n++; });
      float go = p.lessons < 2 ? 1 : moved ? 0.6f : 0.25f, to = sum + ((go < 0.3f ? std::min(is, 2 * sum) : is) - sum) * go; each_cell(r, [&](int c) { float& q = p.cost[size_t(c)]; q = to * (0.9f * q / sum + 0.1f / float(n)); });
    }
    p.learned = s.number;
  }
  void ping(size_t i) { Mark m{now_ns()}; say(i, PING, &m, sizeof m); }

  // Players: folders appear and disappear
  void find_players() {
    std::vector<std::string> names; if (DIR* d = opendir(folder.c_str())) { while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name); closedir(d); }
    for (auto& p : players) if (p && std::find(names.begin(), names.end(), p->name) == names.end()) { for (auto& v : vms) if (v) { std::erase_if(v->batches, [&](Batch& b) { return players[size_t(b.player)] == p; }); if (v->player >= 0 && players[size_t(v->player)] == p) v->player = -1; } p.reset(); }
    for (auto& n : names) {
      if (std::any_of(players.begin(), players.end(), [&](auto& p) { return p && p->name == n; })) continue;
      int c = open((folder + "/" + n + "/camera").c_str(), O_RDONLY | O_CLOEXEC); struct stat s; if (c < 0) continue; if (fstat(c, &s) || s.st_size < off_t(sizeof(CpuwCamera))) { close(c); continue; }
      void* m = mmap(nullptr, sizeof(CpuwCamera), PROT_READ, MAP_SHARED, c, 0); close(c); if (m == MAP_FAILED) continue;
      auto p = std::make_unique<Player>(); p->name = n; p->watched = std::make_unique<Watched>(static_cast<CpuwCamera*>(m), wake); p->last_done = now;
      if (!(p->frame = open_frame(folder + "/" + n + "/frame"))) continue; p->shown_last = p->frame->newest; p->exposure = p->iris.look(std::vector<float>(METERS, -1e10f).data(), -1);
      auto hole = std::find(players.begin(), players.end(), nullptr); if (hole != players.end()) *hole = std::move(p); else players.push_back(std::move(p));
    }
  }
  static CpuwFrame* open_frame(const std::string& path) {  // an existing one goes on, so numbers keep rising after a restart
    auto map = [](int f) { void* m = mmap(nullptr, sizeof(CpuwFrame), PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); close(f); return m == MAP_FAILED ? nullptr : static_cast<CpuwFrame*>(m); };
    struct stat s; int f = open(path.c_str(), O_RDWR | O_CLOEXEC); if (f >= 0) { if (!fstat(f, &s) && s.st_size == off_t(sizeof(CpuwFrame))) { CpuwFrame* m = map(f); if (m && m->magic == CPUW_FRAME_MAGIC && m->version == CPUW_FRAME_VERSION) return m; if (m) munmap(m, sizeof(CpuwFrame)); } else close(f); }
    std::string fresh = path + ".new"; f = open(fresh.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0660); if (f < 0) return nullptr; if (ftruncate(f, sizeof(CpuwFrame))) { close(f); return nullptr; }
    CpuwFrame* m = map(f); if (m) { m->version = CPUW_FRAME_VERSION; m->width = WIDTH; m->height = HEIGHT; m->slots = CPUW_SLOTS; atom(m->magic).store(CPUW_FRAME_MAGIC); rename(fresh.c_str(), path.c_str()); } return m;
  }
  // Speeds are relative: their middle is 1, and the remembered costs follow, so neither can drift.
  void settle_speeds() {
    double sum = 0; int n = 0; for (auto& v : vms) if (v && v->ready) sum += std::log(v->speed), n++; if (!n) return; double middle = std::exp(sum / n);
    for (auto& v : vms) if (v && v->ready) v->speed /= middle; for (auto& p : players) if (p) for (auto& c : p->cost) c /= float(middle);
  }
  // How many VMs each player gets: enough to draw in half the time between two cameras, within the player's minimum and maximum, the nearest first.
  void share_out() {
    int near = 0, there = 0; for (auto& v : vms) if (v && v->usable(now)) there++, near += v->trip < NEAR; double asked = 0; std::vector<int> want(players.size()), least(players.size());
    for (size_t k = 0; k < players.size(); k++) if (auto& p = players[k]) {
      CpuwCamera c; if (!p->watched->read(c)) continue; double power = 0; for (auto& v : vms) if (v && v->usable(now)) power += v->power() / std::max(1, there); double total = std::accumulate(p->cost.begin(), p->cost.end(), 0.0);
      int need = power > 0 ? int(std::ceil(std::min(1e4, total / (power * std::clamp(p->interval * 0.5, 0.006, 0.025))))) : 1; if (need >= p->vms * 0.8) p->few_since = now; if (need < p->vms && now - p->few_since < 3) need = p->vms;
      int low = std::max(1, int(std::min(c.min_vms, 4096u))), high = c.max_vms ? std::max(low, int(std::min(c.max_vms, 4096u))) : 4096; least[k] = c.min_vms ? low : 1; want[k] = std::clamp(need, low, high); asked += want[k];
    }
    int have = near ? near : there; if (asked > have) for (auto& w : want) if (w) w = std::max(1, int(w * have / asked));
    std::vector<size_t> order; for (size_t i = 0; i < vms.size(); i++) if (vms[i]) { if (vms[i]->usable(now) && (vms[i]->trip < NEAR || !near)) order.push_back(i); else vms[i]->player = -1; }
    // The steadiest first; the VMs in use have a small advantage, so the choice rests.
    auto rank = [&](size_t i) { return vms[i]->lag + 2 * vms[i]->sway - (vms[i]->player >= 0 ? 0.001 : 0); }; std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { double x = rank(a), y = rank(b); return x != y ? x < y : a < b; });
    for (size_t k = 0; k < players.size(); k++) if (auto& p = players[k]) {
      // A VM joins only if the picture is done sooner with it: less work for each, but the wait is for the latest of them.
      double total = std::accumulate(p->cost.begin(), p->cost.end(), 0.0), power = 0, best = 1e30; int n = 0, good = 0, given = 0;
      for (size_t i : order) if (vms[i]->player == int(k) || vms[i]->player < 0) { if (n >= want[k]) break; n++; power += vms[i]->power(); double done = total / power + vms[i]->lag + 2 * vms[i]->sway; if (done < best || n <= least[k]) best = std::min(best, done), good = n; }
      for (size_t i : order) if (vms[i]->player == int(k) || vms[i]->player < 0) vms[i]->player = given < good ? given++, int(k) : -1;
      p->vms = std::max(1, given);
    }
    for (auto& v : vms) if (v && v->player < 0) v->lag *= 0.998, v->sway *= 0.998;  // so a VM that was left out is tried again
  }

  // Pictures
  void give(size_t i, size_t player, const std::shared_ptr<Shot>& s, std::vector<int> tiles, bool extra) {
    Remote& v = *vms[i]; std::sort(tiles.begin(), tiles.end(), [&](int a, int b) { float x = s->tiles[size_t(a)].cost, y = s->tiles[size_t(b)].cost; return x != y ? x > y : a < b; });  // costly ones first, so the cores of the VM end together
    Job j{++batches, s->eye, extra, uint32_t(tiles.size())}; std::vector<Box> boxes; double cost = 0, most = 0;
    for (int t : tiles) { Tiled& q = s->tiles[size_t(t)]; Rect r = q.at; boxes.push_back({uint16_t(r.x0), uint16_t(r.y0), uint16_t(r.x1), uint16_t(r.y1)}); cost += q.cost; most = std::max(most, double(q.cost)); s->latest[size_t(t)] = j.batch; s->copies[size_t(t)]++; }
    double work = std::max(cost / v.power(), most / v.speed), start = std::max(now + v.trip / 2, extra && !v.batches.empty() ? now + v.batches.front().work / 2 : v.free_at); v.free_at = std::max(v.free_at, now + v.trip / 2) + work; size_t n = tiles.size(); const double plain = start + work + v.trip / 2;
    v.batches.push_back({j.batch, s, std::move(tiles), std::vector<char>(n), std::vector<char>(n), work, plain, plain + v.lag, extra, int(player)}); say(i, JOB, &j, sizeof j, boxes.data(), boxes.size() * sizeof(Box));
  }
  static bool jumped(const Eye& a, const Eye& b) {  // faster than anything flies, or another time or planet
    double t = b.time - a.time, move = 0; for (int i = 0; i < 3; i++) move += (b.pos[i] - a.pos[i]) * (b.pos[i] - a.pos[i]); if (a.planet != b.planet || !(t >= 0 && t < 2)) return true;
    double high = std::fabs(length(V3{a.pos[0], a.pos[1], a.pos[2]}) - RADIUS[a.planet]); return std::sqrt(move) > 50 + std::max(t, 0.05) * (5000 + 5 * high);
  }
  void begin(size_t k) {
    Player& p = *players[k]; CpuwCamera c; if (p.flying.size() >= FLYING || !p.watched->read(c)) return;
    if (c.number == p.camera) return; Eye eye = eye_of(c); eye.exposure = p.exposure; if (!sane(eye)) return; if (jumped(p.last, eye)) p.settled = false;
    if (!p.settled) { for (auto& s : p.flying) if (s->blind) return; } std::vector<size_t> mine; for (size_t i = 0; i < vms.size(); i++) if (vms[i] && vms[i]->ready && vms[i]->player == int(k)) mine.push_back(i); if (mine.empty()) return;
    // Start when half of the power is about to run out of work: earlier only adds delay, later leaves VMs idle. Late VMs hold nobody up.
    double idle = 0, power = 0; int cores = 0; for (size_t i : mine) { Remote& v = *vms[i]; if (v.batches.empty() || (v.free_at - now < v.trip + 0.0005 && now < v.batches.front().due)) idle += v.power(); power += v.power(); cores += v.cores; }
    if (!p.flying.empty() && idle < power * 0.5) return;
    if (p.camera && c.number > p.camera) p.interval += (std::clamp((now - p.arrived) / double(c.number - p.camera), 0.002, 0.2) - p.interval) * 0.05; p.camera = c.number; p.arrived = now;
    auto s = std::make_shared<Shot>(); p.last = eye; s->blind = !p.settled; s->number = ++p.begun; s->camera = c.number; s->input_ns = c.input_ns; s->eye = eye; s->view = view_of(eye).camera; s->heatmap = c.heatmap == 1; s->start = now; s->vms = int(mine.size());
    Cells cost = p.lessons ? turn(p.cost, p.seen_by, s->view) : p.cost; double total = std::accumulate(cost.begin(), cost.end(), 0.0); s->tiles = cut(cost, square == 32 ? float(total / (cores * 6)) : 1e30f);
    // A VM that still has much to do gets less. Small differences are left alone, so regions rest.
    std::vector<double> late(vms.size()), can(vms.size()), sorted; for (size_t i : mine) late[i] = vms[i]->batches.empty() ? 0 : std::max(0.0, vms[i]->free_at - now) + std::max(0.0, now - vms[i]->batches.front().due) * 2, sorted.push_back(late[i]);
    std::nth_element(sorted.begin(), sorted.begin() + long(sorted.size() / 2), sorted.end()); double middle = sorted[sorted.size() / 2], span = total / power; for (size_t i : mine) late[i] = std::fabs(late[i] - middle) < std::max(0.002, span * 0.2) ? 0 : std::max(0.0, late[i] - middle);
    double sum = 0; for (size_t i : mine) sum += can[i] = vms[i]->power() * std::max(0.3, 1 - 0.5 * late[i] / (span + 1e-6)); if (sum <= 0) for (size_t i : mine) sum += can[i] = 1; for (auto& x : can) x /= sum;
    p.regions.give(s->tiles, can); s->total = total; s->owner = p.regions.owner; size_t n = s->tiles.size(); s->left = int(n); s->have.assign(n, 0); s->latest.assign(n, 0); s->copies.assign(n, 0);
    if (p.spare.empty()) p.spare.emplace_back(CPUW_PIXEL_BYTES); s->pixels = std::move(p.spare.back()); p.spare.pop_back(); p.flying.push_back(s);
    std::vector<std::vector<int>> parts(vms.size()); for (size_t t = 0; t < n; t++) parts[size_t(s->tiles[t].owner)].push_back(int(t)); for (size_t i : mine) if (!parts[i].empty() && vms[i]->ready) give(i, k, s, std::move(parts[i]), false);
  }
  // Tiles whose VM is late or gone are drawn a second time by the VMs that are free first. The first copy wins.
  void catch_up(size_t k) {
    Player& p = *players[k];
    for (auto& s : p.flying) {
      if (!s->left) continue; double worst = 0; std::vector<uint64_t> fine;
      for (auto& v : vms) if (v) for (auto& b : v->batches) if (b.shot == s) { double over = now - b.due; if (over > std::max(0.0015, 2.5 * v->sway)) worst = std::max(worst, over); else fine.push_back(b.id); }
      if (worst == 0 && !s->orphans) continue; std::sort(fine.begin(), fine.end()); std::vector<int> missing; for (size_t t = 0; t < s->tiles.size(); t++) if (!s->have[t] && !std::binary_search(fine.begin(), fine.end(), s->latest[t])) missing.push_back(int(t));
      if (missing.empty()) { s->orphans = false; continue; }
      struct Helper { size_t vm; double at; std::vector<int> tiles; }; std::vector<Helper> help;
      for (size_t i = 0; i < vms.size(); i++) if (auto& v = vms[i]; v && v->usable(now) && (v->player == int(k) || v->player < 0) && !std::any_of(v->batches.begin(), v->batches.end(), [&](Batch& b) { return now > b.due + 0.001 || (b.shot == s && b.extra); })) help.push_back({i, v->trip + (v->batches.empty() ? 0 : std::max(0.0, v->batches.front().due - now)), {}});
      if (help.empty()) continue; std::sort(missing.begin(), missing.end(), [&](int a, int b) { return s->tiles[size_t(a)].cost > s->tiles[size_t(b)].cost; });
      for (int t : missing) {
        if (s->copies[size_t(t)] >= 6) continue; bool alone = true; for (auto& v : vms) if (v) for (auto& b : v->batches) if (b.shot == s && b.id == s->latest[size_t(t)]) alone = false;
        double cost = s->tiles[size_t(t)].cost; Helper* best = nullptr; for (auto& h : help) if (!best || h.at < best->at) best = &h;
        if (!alone) { if (best->at + cost > std::max(0.004, worst * 2) || s->again > 0.12 * s->total) continue; s->again += cost; }  // it will probably arrive before a second copy would. And second copies must not eat the VMs
        best->tiles.push_back(t); best->at += cost / vms[best->vm]->power();
      }
      for (auto& h : help) if (!h.tiles.empty()) { p.extra += int(h.tiles.size()); give(h.vm, k, s, std::move(h.tiles), true); }
    }
    auto stuck = [&](auto& v) { return v && !v->batches.empty() && v->player == int(k) && now - v->batches.front().due > std::max(0.25, 3 * v->batches.front().work); };
    if (std::count_if(vms.begin(), vms.end(), stuck) * 3 < p.vms) for (auto& v : vms) if (stuck(v)) { v->falls = std::min(v->falls + 1, 4); v->rest_until = now + 0.25 * (1 << v->falls); v->player = -1; }  // rest it, longer each time. When many are late, the picture is just harder than expected
  }
  void finish(size_t k) {
    Player& p = *players[k];
    while (!p.flying.empty() && !p.flying.front()->left) {
      auto s = p.flying.front(); p.flying.pop_front();
      if (s->blind || p.settled) { p.exposure = p.iris.look(s->meter.data(), s->blind ? -1 : std::clamp(s->eye.time - p.light_time, 0.0, 1.0)); p.light_time = s->eye.time; p.settled = true; }
      if (s->blind) { p.camera = 0; p.spare.push_back(std::move(s->pixels)); continue; }  // draw it again, with the right exposure
      const uint64_t number = ++p.shown_last; CpuwSlot& o = p.frame->slot[number % CPUW_SLOTS]; atom(o.number).store(0); std::atomic_thread_fence(std::memory_order_seq_cst); now = now_s();
      double pace = std::clamp(now - p.last_done, 0.0, 1.0); ease(p, *s, pace); if (s->heatmap) paint(p, o.pixels); else memcpy(o.pixels, s->pixels.data(), CPUW_PIXEL_BYTES);
      o.camera = s->camera; o.input_ns = s->input_ns; o.time = s->eye.time; o.vms = uint32_t(s->vms); for (int i = 0; i < STAGES; i++) o.cpu_s[i] = float(p.cpu_s[i]), p.cpu_s[i] = 0;  // everything the VMs reported since the last picture, second copies too
      o.done_ns = now_ns(); atom(o.number).store(number); atom(p.frame->newest).store(number); atom(p.frame->wake).fetch_add(1); syscall(SYS_futex, &p.frame->wake, FUTEX_WAKE, 1 << 30, nullptr, nullptr, 0);
      p.pictures++; p.gap = std::max(p.gap, pace); p.last_done = now; p.delay += now - s->start; p.spare.push_back(std::move(s->pixels));
      for (size_t i = 0; i < vms.size(); i++) if (vms[i]) { std::vector<uint64_t> drop; for (auto& b : vms[i]->batches) if (b.shot == s && std::find(b.got.begin(), b.got.end(), 0) != b.got.end()) drop.push_back(b.id); for (uint64_t id : drop) { Mark m{id}; say(i, DROP, &m, sizeof m); } }
    }
  }
  // The heatmap: a colour per VM, bright where a tile costs much, both eased over time. No text.
  void ease(Player& p, const Shot& s, double pace) {
    float slow = float(1 - std::exp(-pace / 0.6)), quick = float(1 - std::exp(-pace / 0.25)), top = 1e-9f;
    for (size_t i = 0; i < GRID; i++) {
      p.shown[i] += (p.cost[i] - p.shown[i]) * slow; top = std::max(top, p.shown[i]); double turn = s.owner[i] * 0.61803398875 * 2 * M_PI;
      p.tint_u[i] += (float(128 + 62 * std::cos(turn)) - p.tint_u[i]) * quick; p.tint_v[i] += (float(128 + 62 * std::sin(turn)) - p.tint_v[i]) * quick;
    }
    p.brightest = p.brightest > 0 ? p.brightest + (top - p.brightest) * slow : top;
  }
  static void paint(const Player& p, uint8_t* out) {
    Cells light(GRID);
    for (int y = 0; y < DOWN; y++) for (int x = 0; x < ACROSS; x++) {  // soft, so one odd cell does not sparkle
      float sum = 0; for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) sum += p.shown[size_t(std::clamp(y + j, 0, DOWN - 1) * ACROSS + std::clamp(x + i, 0, ACROSS - 1))] * float((2 - j * j) * (2 - i * i)) / 16; light[size_t(y * ACROSS + x)] = 50 + 165 * std::sqrt(std::min(1.f, sum / p.brightest));
    }
    auto spread = [](const Cells& from, uint8_t* to, int wide, int high, int step) {  // smooth between the middles of the cells
      std::vector<float> a(size_t(wide) * DOWN); for (int y = 0; y < DOWN; y++) for (int x = 0; x < wide; x++) { float f = std::clamp((float(x) + 0.5f) / float(step) - 0.5f, 0.f, ACROSS - 1.001f); size_t i = size_t(y * ACROSS + int(f)); f -= std::floor(f); a[size_t(y * wide + x)] = from[i] * (1 - f) + from[i + 1] * f; }
      for (int y = 0; y < high; y++) { float f = std::clamp((float(y) + 0.5f) / float(step) - 0.5f, 0.f, DOWN - 1.001f); const float *r = &a[size_t(int(f) * wide)], *q = r + wide; f -= std::floor(f); for (int x = 0; x < wide; x++) to[y * wide + x] = uint8_t(r[x] * (1 - f) + q[x] * f + 0.5f); }
    };
    spread(light, out, WIDTH, HEIGHT, CELL); spread(p.tint_u, out + WIDTH * HEIGHT, WIDTH / 2, HEIGHT / 2, CELL / 2); spread(p.tint_v, out + WIDTH * HEIGHT * 5 / 4, WIDTH / 2, HEIGHT / 2, CELL / 2);
  }
  void report(double seconds) {
    int ready = 0; for (auto& v : vms) ready += v && v->ready;
    for (auto& p : players) if (p) {
      double total = std::accumulate(p->cost.begin(), p->cost.end(), 0.0), power = 0, cores = 0, taken = 0; for (auto& v : vms) if (v && v->ready && v->player >= 0 && players[size_t(v->player)] == p) power += v->power(), cores += v->cores, taken += v->taken * v->cores; if (p->pictures) printf("{\"player\":\"%s\",\"fps\":%.1f,\"gap_ms\":%.1f,\"draw_ms\":%.1f,\"vms\":%d,\"ready\":%d,\"picture_cpu_s\":%.3f,\"cpu_s\":%.2f,\"useful_cpu_s\":%.2f,\"of_all_cores\":%.3f,\"twice\":%d,\"lost\":%d,\"busy\":%.2f,\"taken_by_host\":%.3f,\"late_ms\":%.2f}\n", p->name.c_str(), p->pictures / seconds, p->gap * 1000, p->delay / p->pictures * 1000, p->vms, ready, total, p->spent / seconds, p->useful / seconds, cores > 0 ? p->useful / seconds / cores : 0, p->extra, p->lost, cores > 0 ? power / cores : 0, cores > 0 ? taken / cores : 0, p->off / std::max(1, p->offs) * 1000); p->off = 0; p->offs = 0;
      p->pictures = p->extra = p->lost = 0; p->gap = p->useful = p->spent = p->delay = 0;
    }
    fflush(stdout);
  }
  void run() {
    epoll_event ev{EPOLLIN, {.u64 = 0}}; epoll_ctl(poll, EPOLL_CTL_ADD, wake, &ev); double slow = 0, second = now, pinged = 0; std::vector<epoll_event> events(256);
    for (;;) {
      bool flying = std::any_of(players.begin(), players.end(), [](auto& p) { return p && !p->flying.empty(); }); int n = epoll_wait(poll, events.data(), int(events.size()), flying ? 1 : 20); now = now_s();
      for (int e = 0; e < n; e++) {
        if (!events[size_t(e)].data.u64) { uint64_t x; if (::read(wake, &x, 8) < 0) {} continue; } size_t i = size_t(events[size_t(e)].data.u64 - 1); uint32_t what = events[size_t(e)].events; Remote& v = *vms[i]; if (v.link.fd < 0) continue;
        if (what & EPOLLOUT) { int bad = 0; socklen_t len = sizeof bad; if (v.connecting && (getsockopt(v.link.fd, SOL_SOCKET, SO_ERROR, &bad, &len) || bad)) { fall(i, "refused"); continue; } v.connecting = false; if (!v.link.flush()) { fall(i, "cannot send"); continue; } listen_to(i); }
        if (what & (EPOLLIN | EPOLLHUP | EPOLLERR)) { v.heard = now; if (!v.link.hear([&](uint32_t type, const uint8_t* d, size_t s) { return hear(i, type, d, s); })) fall(i, "closed or broken"); }
      }
      now = now_s();
      if (now - pinged > 0.1) { pinged = now; for (size_t i = 0; i < vms.size(); i++) if (vms[i]) { Remote& v = *vms[i]; if (v.ready) ping(i); if (v.link.fd >= 0 && now - v.heard > 1.5) fall(i, "silent"); if (!v.wanted) { fall(i, "left the list"); vms[i].reset(); } else if (v.link.fd < 0 && now > v.retry) connect_to(i); } settle_speeds(); share_out(); }
      if (now - slow > 0.5) { slow = now; read_list(); find_players(); share_out(); }
      if (now - second > 1) { report(now - second); second = now; }
      for (size_t k = 0; k < players.size(); k++) if (players[k]) { finish(k); begin(k); catch_up(k); }
    }
  }
};
}  // namespace
int serve(const std::string& workers) {
  Server s; s.list = workers; for (size_t i = 1; i <= s.folder.size(); i++) if (i == s.folder.size() || s.folder[i] == '/') mkdir(s.folder.substr(0, i).c_str(), 0770);
  std::thread([folder = s.folder] { for (;;) try { answer_surface(folder); } catch (const std::exception& e) { fprintf(stderr, "engine: %s\n", e.what()); sleep(1); } }).detach();
  s.run(); return 0;
}
}  // namespace cw
