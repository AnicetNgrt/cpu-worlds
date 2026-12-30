// Hands out the pieces of every player's pictures to the drawing VMs, and gives the answers to the joiner.
// Every VM gets the next pieces as soon as it has little left, so a slow one simply takes fewer. Nobody has a fixed share.
// - Every VM begins with a connected run of pieces, as long as its speed in the pictures before suggests, about where it was then: what the
//   renderer prepares for one piece serves the next. When its run is done it takes from the end of the run that would end last.
// - When all pieces of a picture are given out, the next one starts, with the camera of that moment. It is the turn of the player for whom
//   the least has been drawn so far, so nobody waits for another and everybody gets the same share.
// - The dealer knows how fast each VM works, and so when each piece should come. A VM that would be the last to finish a picture begins the
//   next one instead, and a piece that a slow VM holds is drawn once more by a fast one. The first answer counts.
#pragma once
#include "join.hpp"
#include "../worker/server/pieces.hpp"
#include <algorithm>
#include <arpa/inet.h>
#include <list>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace deal {
using Bytes = std::vector<uint8_t>;
using Clock = std::chrono::steady_clock;
inline double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

constexpr unsigned tile = 64 * 16; // pixels a thread of a VM takes at a time, see crew.hpp

struct View { // what a picture shows
  uint16_t w = 0, h = 0, quality = 0;
  bool still = false; // a JPEG that stands alone, not a part of the video
  Bytes state; // the state of the world it needs, then its camera, as the VMs read them
};
struct Settings {
  unsigned wide = 128, high = 64; // a piece
  double ahead = 2;               // pieces waiting in a VM, beside those that its threads work on
  size_t under_way = 3;           // pictures of one player
};

class Dealer {
public:
  // next: the picture a player should see now, or false if there is none. Called whenever VMs run out of pieces, with the dealer locked.
  using Next = std::function<bool(View &, uint32_t picture)>;
  // told: a picture's pieces are all there. seconds since it started, CPU-seconds of all VMs, who drew what
  struct Area { uint16_t x, y, w, h; uint32_t vm, cpu; }; // cpu: us
  using Told = std::function<void(uint32_t picture, double seconds, double cpu, const std::vector<Area> &)>;

  explicit Dealer(Settings s) : set(s) {}

  void enter(uint32_t id, Next next, join::Give give, Told told) {
    std::lock_guard l(gate);
    auto &p = players[id];
    p.id = id, p.next = std::move(next), p.told = std::move(told);
    p.join = std::make_shared<join::Player>(id, std::move(give));
    for (const auto &[k, o] : players) if (k != id && !o.waits) p.had = std::max(p.had, o.had); // a new player begins where the others are
    feed();
  }
  // Never more than so many VMs draw for this player.
  void limit(uint32_t id, unsigned most) { std::lock_guard l(gate); if (const auto p = players.find(id); p != players.end()) p->second.most = std::max(1u, most), staff(), feed(); }
  void key(uint32_t id) { std::lock_guard l(gate); if (const auto p = players.find(id); p != players.end()) p->second.join->askKey(); }
  void leave(uint32_t id) {
    std::lock_guard l(gate);
    shots.remove_if([&](const Shot &s) { return s.player == id; });
    players.erase(id);
  }
  // A player that had no picture to show has one again.
  void stir(uint32_t id) {
    std::lock_guard l(gate);
    const auto p = players.find(id);
    if (p == players.end() || !p->second.waits) return;
    // Who was away does not make up for it.
    double level = 1e300;
    for (const auto &[k, o] : players) if (!o.waits) level = std::min(level, o.had);
    if (level < 1e300) p->second.had = std::max(p->second.had, level);
    p->second.waits = false;
    feed();
  }

  // Serves one VM until its connection ends.
  void serve(int fd) {
    int one = 1, room = 8 << 20;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
    pieces::Hello h;
    if (!read(fd, &h, sizeof h) || h.magic != pieces::magic || !h.cores || h.cores > 1024) { close(fd); return; }
    VM vm;
    vm.fd = fd, vm.cores = h.cores, vm.number = h.number;
    {
      std::lock_guard l(gate);
      vm.id = ++born;
      vms.push_back(&vm);
      staff();
      feed();
    }
    Bytes body;
    for (pieces::Answer a; read(fd, &a, sizeof a) && a.size <= pieces::largest;) {
      body.resize(a.size);
      if (!read(fd, body.data(), a.size)) break;
      take(vm, a, body);
    }
    {
      std::lock_guard l(gate);
      vms.erase(std::find(vms.begin(), vms.end(), &vm));
      for (Shot &s : shots) for (Piece &p : s.pieces) {
        const auto has = std::find(p.holders.begin(), p.holders.end(), vm.id);
        if (has == p.holders.end()) continue;
        p.holders.erase(has);
        if (p.holders.empty() && !p.done) ++s.fresh;
      }
      staff();
      feed();
    }
    close(fd);
  }

  struct Count { double idle = 0; unsigned pictures = 0, given = 0, twice = 0, refused = 0; };
  Count count() { std::lock_guard l(gate); return total; }
  struct Seen { unsigned id, cores, pieces, number; double cpu, idle; };
  std::vector<Seen> seen() { std::lock_guard l(gate); std::vector<Seen> v; for (VM *m : vms) v.push_back({m->id, m->cores, m->drawn, m->number, m->cpu, m->idle}); return v; }

private:
  struct Piece { uint16_t x, y, w, h; std::vector<unsigned> holders; bool done = false; unsigned run = 0; Clock::time_point due{}; }; // due: when the first holder should be done
  struct Shot {
    uint32_t number, player;
    View view;
    std::vector<Piece> pieces;
    std::vector<Area> areas; // that are there
    unsigned fresh = 0, left = 0; // pieces nobody has got, pieces not there yet
    double cpu = 0;
    Clock::time_point began;
    std::vector<unsigned> barred; // VMs whose world has moved on
  };
  struct VM {
    int fd = -1;
    unsigned number = 0, id = 0, cores = 0, tiles = 0, held = 0; // tiles and pieces it has not answered
    unsigned drawn = 0;
    double cpu = 0, idle = 0;
    double speed = 0; // cost it gets done per second
    double did = 0, owes = 0, rested = 0; // cost done and seconds idle since `from`, cost of what it holds
    Clock::time_point from = Clock::now();
    std::vector<uint32_t> knows;
  };
  struct Player {
    uint32_t id = 0;
    Next next;
    Told told;
    std::shared_ptr<join::Player> join;
    std::vector<double> cost;  // CPU-seconds of each piece, as last measured
    unsigned most = ~0u;
    std::vector<unsigned> team; // the VMs that draw for him, if not all
    double had = 0;     // what was given out for him so far, in CPU-seconds
    bool waits = false; // had no picture when asked last
  };
  Settings set;
  std::mutex gate;
  std::map<uint32_t, Player> players;
  std::list<Shot> shots; // under way, oldest first
  std::vector<VM *> vms;
  unsigned born = 0;
  uint32_t numbers = 0;
  Count total;

  static bool read(int fd, void *to, size_t n) {
    for (auto *p = static_cast<uint8_t *>(to); n;) {
      const ssize_t got = recv(fd, p, n, 0);
      if (got <= 0) return false;
      p += got, n -= size_t(got);
    }
    return true;
  }
  static bool barred(const Shot &s, const VM &v) { return std::find(s.barred.begin(), s.barred.end(), v.id) != s.barred.end(); }
  static unsigned tiles(const Piece &p) { return (p.w + 63u) / 64 * ((p.h + 15u) / 16); }

  bool may(const Player &p, const VM &v) const { return p.most >= vms.size() || std::find(p.team.begin(), p.team.end(), v.id) != p.team.end(); }
  bool may(const Shot &s, const VM &v) const { return may(players.at(s.player), v); }
  // Who wants few VMs keeps his as long as they are there. New ones are those that draw for the fewest others.
  void staff() {
    std::map<unsigned, unsigned> taken;
    for (VM *v : vms) taken[v->id] = 0;
    for (auto &[id, p] : players) {
      if (p.most >= vms.size()) { p.team.clear(); continue; }
      p.team.erase(std::remove_if(p.team.begin(), p.team.end(), [&](unsigned v) { return !taken.count(v); }), p.team.end());
      if (p.team.size() > p.most) p.team.resize(p.most);
      for (unsigned v : p.team) ++taken[v];
    }
    for (auto &[id, p] : players) while (p.most < vms.size() && p.team.size() < p.most) {
      const VM *best = nullptr;
      for (const VM *v : vms) if (!may(p, *v) && (!best || taken[v->id] < taken[best->id] || (taken[v->id] == taken[best->id] && speed(*v) > speed(*best)))) best = v;
      p.team.push_back(best->id), ++taken[best->id];
    }
  }

  // A VM that does not read its orders is lost: they are small.
  static void send(VM &v, const void *data, size_t n) {
    if (::send(v.fd, data, n, MSG_DONTWAIT | MSG_NOSIGNAL) != ssize_t(n)) shutdown(v.fd, SHUT_RDWR);
  }

  void give(VM &v, Shot &s, Piece &p) {
    if (std::find(v.knows.begin(), v.knows.end(), s.number) == v.knows.end()) {
      Bytes b(sizeof(pieces::Order) + s.view.state.size());
      const pieces::Order o{pieces::look, s.number, 0, 0, s.view.w, s.view.h, uint32_t(s.view.state.size())};
      std::memcpy(b.data(), &o, sizeof o);
      std::memcpy(b.data() + sizeof o, s.view.state.data(), s.view.state.size());
      send(v, b.data(), b.size());
      v.knows.push_back(s.number);
      if (v.knows.size() > pieces::known) v.knows.erase(v.knows.begin());
    }
    const pieces::Order o{pieces::draw, s.number, p.x, p.y, p.w, p.h, 0};
    send(v, &o, sizeof o);
    if (p.holders.empty()) --s.fresh; else ++total.twice;
    p.holders.push_back(v.id);
    Player &who = players.at(s.player);
    const double cost = who.cost[size_t(&p - s.pieces.data())];
    who.had += cost;
    if (p.holders.size() == 1) p.due = Clock::now() + std::chrono::microseconds(int64_t(1e6 * takes(v, cost)));
    v.tiles += tiles(p), ++v.held, v.owes += cost;
    ++total.given;
  }

  // The player whose picture this VM should begin next.
  Player *turn(const VM &v) {
    Player *best = nullptr;
    for (auto &[id, p] : players) {
      if (p.waits || !may(p, v)) continue;
      const size_t n = size_t(std::count_if(shots.begin(), shots.end(), [id = id](const Shot &s) { return s.player == id; }));
      if (n < set.under_way && (!best || p.had < best->had)) best = &p;
    }
    return best;
  }
  void start(Player *best) {
    Shot s;
    s.number = ++numbers, s.player = best->id;
    if (!best->next(s.view, s.number)) { best->waits = true; return; }
    s.began = Clock::now();
    // No piece is narrower or lower than 32: the one before takes the rest.
    const auto cut = [](unsigned all, unsigned step, unsigned at) { return all - at < step + 32 ? all - at : step; };
    for (unsigned y = 0, h; y < s.view.h; y += h) {
      h = cut(s.view.h, set.high, y);
      for (unsigned x = 0, w; x < s.view.w; x += w) {
        w = cut(s.view.w, set.wide, x);
        s.pieces.push_back({uint16_t(x), uint16_t(y), uint16_t(w), uint16_t(h), {}});
      }
    }
    s.fresh = s.left = unsigned(s.pieces.size());
    if (best->cost.size() != s.pieces.size()) best->cost.assign(s.pieces.size(), .01);
    runs(s, best->cost);
    join::Head h{};
    h.quality = s.view.quality, h.player = best->id, h.picture = s.number, h.w = s.view.w, h.h = s.view.h, h.left = s.view.still;
    best->join->begin(h);
    shots.push_back(std::move(s));
  }

  static double speed(const VM &v) { return std::max(v.speed, 1e-3 * v.cores); }
  // Seconds until this VM would be done with a piece that it gets now.
  static double takes(const VM &v, double cost) { return (v.owes + cost) / speed(v); }
  // Everybody else has done the rest of the picture long before this VM is done with one more piece of it.
  bool last(const Shot &s, const VM &v) const {
    const auto &cost = players.at(s.player).cost;
    double left = 0, others = 0;
    unsigned n = 0;
    for (size_t k = 0; k < s.pieces.size(); k++) if (s.pieces[k].holders.empty() && !s.pieces[k].done) left += cost[k], ++n;
    for (const VM *m : vms) if (m != &v && may(s, *m)) left += m->owes, others += speed(*m);
    return others > speed(v) && n && takes(v, left / double(s.pieces.size())) > 1.5 * left / others;
  }

  double ungiven(const Shot &s) const {
    const auto &cost = players.at(s.player).cost;
    double sum = 0;
    for (size_t k = 0; k < s.pieces.size(); k++) if (s.pieces[k].holders.empty() && !s.pieces[k].done) sum += cost[k];
    return sum;
  }
  static bool sameWorld(const Shot &a, const Shot &b) {
    const size_t n = a.view.state.size() - std::min(a.view.state.size(), pieces::camera);
    return a.view.state.size() == b.view.state.size() && !std::memcmp(a.view.state.data(), b.view.state.data(), n);
  }
  // The picture with pieces that nobody has got, for this VM: the one of which the least is left. A VM's world only goes forward,
  // so pictures of a newer world wait until those before are given out.
  Shot *shot(const VM &v) {
    Shot *best = nullptr;
    const Shot *oldest = nullptr;
    double least = 1e300;
    for (Shot &s : shots) {
      if (!s.fresh || !may(s, v) || barred(s, v) || last(s, v)) continue;
      if (!oldest) oldest = &s;
      else if (!sameWorld(*oldest, s)) break;
      const double c = ungiven(s);
      if (c < least) best = &s, least = c;
    }
    return best;
  }
  // A small picture does not wait until a large one of somebody else is given out, unless its player has had more already.
  bool first(const Player &p, const Shot &s) const {
    double all = 0;
    for (double c : p.cost) all += c;
    return p.id != s.player && p.had <= players.at(s.player).had && all < .5 * ungiven(s);
  }

  // Gives every VM its run. VMs stay in the order in which they came, so each finds itself about where it was in the picture before.
  void runs(Shot &s, const std::vector<double> &cost) {
    double all = 0, speeds = 0, at = 0, end = 0;
    for (double c : cost) all += c;
    for (VM *v : vms) {
      if (const double t = since(v->from); t > .5) {
        const double now = v->did / std::max(.1 * t, t - v->rested / v->cores);
        v->speed = v->speed ? .5 * (v->speed + now) : now, v->did = v->rested = 0, v->from = Clock::now();
      }
      if (may(s, *v)) speeds += speed(*v);
    }
    size_t k = 0;
    unsigned some = 0;
    for (VM *v : vms) {
      if (!may(s, *v)) continue;
      some = v->id;
      end += all * speed(*v) / speeds;
      for (; k < s.pieces.size() && at + .5 * cost[k] < end; k++) s.pieces[k].run = v->id, at += cost[k];
    }
    for (; k < s.pieces.size(); k++) s.pieces[k].run = some;
  }

  Piece *fresh(const VM &v, Shot &s) {
    const auto &cost = players.at(s.player).cost;
    std::map<unsigned, double> left;
    for (size_t k = 0; k < s.pieces.size(); k++) {
      const Piece &p = s.pieces[k];
      if (!p.holders.empty() || p.done) continue;
      if (p.run == v.id) return &s.pieces[k];
      left[p.run] += cost[k];
    }
    double latest = -1;
    unsigned from = 0;
    for (const auto &[id, c] : left) {
      double pace = 1e-3; // of a VM that is gone: its run goes first
      for (const VM *m : vms) if (m->id == id) pace = speed(*m);
      if (c / pace > latest) latest = c / pace, from = id;
    }
    for (size_t k = s.pieces.size(); k--;)
      if (s.pieces[k].holders.empty() && !s.pieces[k].done && s.pieces[k].run == from) return &s.pieces[k];
    return nullptr;
  }

  // Everybody who has little left gets more: first a piece that comes late elsewhere, then a new one.
  void feed() {
    for (bool any = true; any;) {
      any = false;
      std::vector<VM *> order = vms;
      std::sort(order.begin(), order.end(), [](const VM *a, const VM *b) { return a->tiles * b->cores < b->tiles * a->cores; });
      for (VM *v : order) {
        const unsigned piece = (set.wide + 63) / 64 * ((set.high + 15) / 16);
        if (v->tiles >= v->cores + set.ahead * piece) continue;
        if (again(*v, false)) { any = true; continue; }
        Shot *s = shot(*v);
        if (Player *p = turn(*v); p && (!s || first(*p, *s))) { start(p); any = true; break; }
        if (!s) continue;
        if (Piece *p = fresh(*v, *s)) give(*v, *s, *p), any = true;
      }
    }
    for (VM *v : vms) if (!v->held) again(*v, true);
  }

  // Once more the piece that would come last of the oldest picture, if this VM is clearly faster. idle: it has nothing else to do.
  bool again(VM &v, bool idle) {
    for (Shot &s : shots) {
      if (s.fresh && !idle) return false;
      if (barred(s, v) || !may(s, v)) continue;
      const auto &cost = players.at(s.player).cost;
      Piece *late = nullptr;
      for (Piece &p : s.pieces)
        if (!p.done && p.holders.size() == 1 && p.holders[0] != v.id && (!late || p.due > late->due)) late = &p;
      if (!late) continue;
      const double mine = takes(v, cost[size_t(late - s.pieces.data())]), theirs = -since(late->due);
      // Late already, or it will be. A piece just given to a VM of the same speed is left alone.
      if (idle ? theirs < mine : theirs < 2 * mine) return false;
      give(v, s, *late);
      return true;
    }
    return false;
  }

  void take(VM &v, const pieces::Answer &a, const Bytes &body) {
    std::shared_ptr<join::Player> to;
    join::Head h{};
    {
      std::lock_guard l(gate);
      v.idle += a.idle * 1e-6, v.cpu += a.cpu * 1e-6, ++v.drawn, total.idle += a.idle * 1e-6;
      const unsigned n = (a.w + 63u) / 64 * ((a.h + 15u) / 16);
      v.tiles -= std::min(n, v.tiles), v.held -= !!v.held, v.rested += a.idle * 1e-6;
      if (!v.held) v.owes = 0;
      const auto s = std::find_if(shots.begin(), shots.end(), [&](const Shot &x) { return x.number == a.picture; });
      if (s != shots.end()) {
        s->cpu += a.cpu * 1e-6;
        const auto p = std::find_if(s->pieces.begin(), s->pieces.end(), [&](const Piece &x) { return x.x == a.x && x.y == a.y; });
        if (p != s->pieces.end() && !p->done) {
          p->holders.erase(std::remove(p->holders.begin(), p->holders.end(), v.id), p->holders.end());
          if (!a.size) {
            ++total.refused, s->barred.push_back(v.id);
            if (p->holders.empty()) ++s->fresh;
            // Nobody has this world any more: the picture is not shown.
            if (std::all_of(vms.begin(), vms.end(), [&](const VM *m) { return barred(*s, *m) || !may(*s, *m); })) players.at(s->player).join->drop(s->number), shots.erase(s);
          }
          else {
            for (unsigned other : p->holders) for (VM *m : vms) if (m->id == other) {
              const pieces::Order o{pieces::forget, s->number, p->x, p->y, p->w, p->h, 0};
              send(*m, &o, sizeof o);
            }
            p->done = true;
            s->areas.push_back({p->x, p->y, p->w, p->h, v.number, a.cpu});
            Player &who = players.at(s->player);
            double &cost = who.cost[size_t(p - s->pieces.begin())];
            v.owes = std::max(0., v.owes - cost);
            // The clock of a thread runs on while strangers have its core. The fastest VM tells what a piece really costs.
            double best = 0;
            for (const VM *m : vms) best = std::max(best, speed(*m) / m->cores);
            cost = .5 * (cost + a.cpu * 1e-6 * speed(v) / v.cores / best), v.did += cost;
            to = who.join;
            h.kind = join::Piece, h.player = who.id, h.picture = s->number, h.x = p->x, h.y = p->y, h.w = p->w, h.h = p->h;
            if (!--s->left) {
              ++total.pictures;
              if (who.told) who.told(s->number, since(s->began), s->cpu, s->areas);
              shots.erase(s);
            }
          }
        }
      }
      feed();
    }
    if (to) to->put(h, body);
  }
};
} // namespace deal
