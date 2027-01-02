// Hands out the pieces of every player's pictures to the drawing VMs, and gives the answers to the joiner.
// Every VM gets the next pieces as soon as it has little left, so a slow one simply takes fewer. Nobody has a fixed share.
// - The VMs draw in groups, each one picture at a time: every VM prepares anew for each picture, and two side by side only make both late. The
//   group is the one with the most pictures a second that shows no much older ones (`more`) than all VMs together would.
// - The pictures of a player start on an even grid of time, as many a second as the VMs can carry, each with the camera of its moment. The grid
//   comes from what the pictures before cost. When no group is free at such a moment, the next sixtieth of a second is tried.
// - Every VM begins with a connected run of pieces, as long as its speed in the pictures before suggests, about where it was then: what the
//   renderer prepares for one piece serves the next. When its run is done it takes from the end of the run that would end last.
// - With several players the groups are small and draw for them side by side. Everybody gets nearly the same number of pictures a second, a view that
//   costs 16 times as much half as many. Who has waited longest comes first, and the VMs he waits for start nothing else.
// - The dealer knows how fast each VM works, and so when each piece should come. A VM that would be the last to finish a picture begins the
//   next one instead, and a piece that a slow VM holds is drawn once more by a fast one. The first answer counts.
// - No picture waits for a VM that has work and says nothing. It is in no new group until it answers.
// - Older pictures come first everywhere. A newer one that is whole waits for them until it is due on the page. What comes later than that is
//   dropped, so nearly every picture that was begun is shown.
#pragma once
#include "join.hpp"
#include "../worker/server/pieces.hpp"
#include "../worker/core.h"
#include <algorithm>
#include <utility>
#include <arpa/inet.h>
#include <cerrno>
#include <cmath>
#include <list>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace deal {
using Bytes = std::vector<uint8_t>;
using Clock = std::chrono::steady_clock;
inline double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

constexpr unsigned tile = 128 * 8; // maximum pixels a thread of a VM takes at a time, see crew.hpp

struct View { // what a picture shows
  uint16_t w = 0, h = 0, quality = 0;
  bool still = false; // a JPEG that stands alone, not a part of the video
  Clock::time_point at = Clock::now(); // the moment of its camera
  Bytes state; // the state of the world it needs, then its camera, as the VMs read them
  uint16_t side = 0, percent = 0; // square of samples, and how many edges should use one ray
};
struct Settings {
  unsigned wide = 128, high = 64; // a piece
  double ahead = .25;             // pieces waiting in a VM for each of its cores, beside those that its threads have
  double more = .05;              // seconds that what a page shows may be older, on average, than if all VMs drew one picture after the other
  double busy = .1;               // share of a new picture that may be left in the group, before the small lead in moment()
};

class Dealer {
public:
  // next: the picture a player should see now, or false if there is none. Called whenever VMs run out of pieces, with the dealer locked.
  using Next = std::function<bool(View &, uint32_t picture)>;
  // told: a picture's pieces are all there. seconds since it started, CPU-seconds of all VMs, who drew what
  struct Area { uint16_t x, y, w, h; uint32_t vm, cpu; }; // cpu: us
  using Told = std::function<void(uint32_t picture, double seconds, double cpu, const std::vector<Area> &)>;
  // stopped: two VMs were lost while they drew the same piece of one picture. What this player sees may bring down the renderer, so nobody
  // draws for him until resume().

  explicit Dealer(Settings s) : set(s) {
    std::thread([this] { // what waits for a moment, not for an answer
      for (;; usleep(1000)) {
        std::lock_guard l(gate);
        for (const auto &[id, p] : players) later |= !p.waits && Clock::now() >= p.look;
        if (later || (!shots.empty() && since(fed) > .05)) feed(); else post(); // time limits run out also when nobody says anything
      }
    }).detach();
  }

  void enter(uint32_t id, Next next, join::Give give, Told told, std::function<void()> stopped) {
    std::lock_guard l(gate);
    auto &p = players[id];
    p.id = id, p.next = std::move(next), p.told = std::move(told), p.stopped = std::move(stopped);
    p.join = std::make_shared<join::Player>(id, std::move(give));
    feed();
  }
  // Never more than so many VMs draw for this player.
  void limit(uint32_t id, unsigned most) { std::lock_guard l(gate); if (const auto p = players.find(id); p != players.end()) p->second.most = std::max(1u, most), staff(), feed(); }
  void key(uint32_t id) { std::lock_guard l(gate); if (const auto p = players.find(id); p != players.end()) p->second.join->askKey(); }
  void leave(uint32_t id) {
    std::lock_guard l(gate);
    quit(id);
    players.erase(id);
    post();
  }
  // A player that had no picture to show has one again.
  void stir(uint32_t id) {
    std::lock_guard l(gate);
    const auto p = players.find(id);
    if (p == players.end() || !p->second.waits || p->second.halted) return;
    p->second.waits = false, p->second.began = Clock::now();
    feed();
  }
  // This player has pressed or let go a key: what he sees now comes before what he saw. A picture of which nobody has begun three quarters is given up,
  // and the next one starts as soon as VMs are free. One that a key has started is kept, or who taps fast would see nothing.
  // elsewhere: he has not come there by flying, so no VM has that place ready.
  void hurry(uint32_t id, bool elsewhere) {
    std::lock_guard l(gate);
    const auto p = players.find(id);
    if (p == players.end() || p->second.halted) return;
    if (elsewhere) p->second.ready.clear(), p->second.since = numbers + 1;
    p->second.hurried = true;
    for (auto s = shots.begin(); s != shots.end();) s = s->player == id && !s->urgent && waits(*s) ? finish(s) : std::next(s);
    p->second.due = p->second.look = std::min(p->second.due, Clock::now());
    feed();
  }
  // What a player sees who was stopped is something else now.
  void resume(uint32_t id) {
    std::lock_guard l(gate);
    if (const auto p = players.find(id); p != players.end() && p->second.halted) p->second.halted = p->second.waits = false, p->second.began = Clock::now(), feed();
  }

  // Serves one VM until its connection ends.
  void serve(int fd) {
    int one = 1, room = 8 << 20, silent = 10000, idle = 5, every = 2; // silent: ms without a sign that orders arrive, then the VM is gone. After `idle` seconds of rest it is asked for one
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    setsockopt(fd, IPPROTO_TCP, TCP_USER_TIMEOUT, &silent, sizeof silent);
    setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof one);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof idle);
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &every, sizeof every);
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
    pieces::Hello h;
    if (!read(fd, &h, sizeof h) || h.magic != pieces::magic || !h.cores || h.cores > 1024) { close(fd); return; }
    VM vm;
    vm.fd = fd, vm.cores = h.cores, vm.number = h.number;
    {
      std::lock_guard l(gate);
      vm.id = ++born;
      for (VM *v : vms) if (v->number == vm.number) v->cut = true, shutdown(v->fd, SHUT_RDWR); // it is here again, so its old connection is dead
      vms.push_back(&vm);
      staff();
      feed();
    }
    Bytes body;
    for (pieces::Answer a; read(fd, &a, sizeof a) && (a.size <= pieces::largest || a.size == pieces::begun);) {
      tcp_info line{};
      if (socklen_t n = sizeof line; !getsockopt(fd, IPPROTO_TCP, TCP_INFO, &line, &n)) {
        std::lock_guard l(gate);
        vm.way = line.tcpi_rtt * 1e-6;
      }
      { std::lock_guard l(gate); vm.heard = Clock::now(); }
      if (a.size == pieces::begun) {
        std::lock_guard l(gate);
        if (Hold *h = hold(vm, a.picture, a.x, a.y)) vm.waiting -= h->waits, h->waits = false, feed();
        continue;
      }
      body.resize(a.size);
      if (!read(fd, body.data(), a.size)) break;
      take(vm, a, body);
    }
    {
      const bool cut = errno && errno != ECONNRESET;
      std::lock_guard l(gate);
      vm.cut |= cut;
      vms.erase(std::find(vms.begin(), vms.end(), &vm));
      for (Shot &s : shots) s.team.erase(std::remove(s.team.begin(), s.team.end(), vm.id), s.team.end());
      std::set<uint32_t> deadly;
      for (Shot &s : shots) for (Piece &p : s.pieces) {
        const auto has = std::find(p.holders.begin(), p.holders.end(), vm.id);
        if (has == p.holders.end()) continue;
        p.holders.erase(has);
        if (p.done) continue;
        if (p.holders.empty()) ++s.fresh;
        // Only a piece that a thread had begun can be the reason, and only if the program ended, not the way to it.
        if (const Hold *h = hold(vm, s.number, p.x, p.y); !vm.cut && h && !h->waits && ++p.lost == 2) deadly.insert(s.player);
      }
      for (uint32_t id : deadly) {
        Player &p = players.at(id);
        quit(id);
        p.halted = p.waits = true;
        p.stopped();
      }
      staff();
      feed();
    }
    close(fd);
  }

  struct Count { double idle = 0; unsigned pictures = 0, given = 0, twice = 0, refused = 0, dropped = 0, wrong = 0, late = 0, stuck = 0; }; // wrong: answers that are no piece of the picture they name. None is shown. late: those that came when their piece or picture was done with. stuck: see unstick()
  Count count() { std::lock_guard l(gate); return total; }
  struct Seen { unsigned id, cores, pieces, number; double cpu, idle, oldest; }; // oldest: seconds since it got the piece that it has owed longest
  std::vector<Seen> seen() {
    std::lock_guard l(gate);
    std::vector<Seen> v;
    for (const VM *m : vms) {
      double oldest = 0;
      for (const Hold &h : m->holds) oldest = std::max(oldest, since(h.given));
      v.push_back({m->id, m->cores, m->drawn, m->number, m->cpu, m->idle, oldest});
    }
    return v;
  }

private:
  struct Piece { uint16_t x, y, w, h; std::vector<unsigned> holders; bool done = false; unsigned run = 0, lost = 0; Clock::time_point due{}; double cost = 0; }; // lost: VMs that went away while they drew it. due: when the first holder should be done. cost: what it took, CPU-seconds
  struct Shot {
    uint32_t number, player;
    View view;
    uint32_t sum = 0; // of the view, see pieces::Answer
    bool urgent = false; // the first one after a key
    std::vector<Piece> pieces;
    std::vector<size_t> rank; // angular order of each piece, empty on the rectangular walk
    std::vector<Area> areas; // that are there
    unsigned fresh = 0, left = 0; // pieces nobody has got, pieces not there yet
    double cpu = 0;
    double took = 0, thought = 0; // CPU-seconds of the pieces that are there, as measured and as foreseen
    Clock::time_point began;
    double draws = 0; // seconds its VMs need for its pieces and those before
    std::vector<unsigned> barred; // VMs whose world has moved on
    std::vector<unsigned> team;   // the VMs that draw it. Nobody: all
    Clock::time_point until{};    // when a newer picture of this player that is whole must go
  };
  struct Hold { uint32_t picture, player; uint16_t x, y; bool waits; double cost; Clock::time_point given; double takes; }; // waits: no thread has begun it. takes: seconds until its answer, as foreseen
  struct Line { uint32_t kind, picture; uint16_t x, y; Bytes bytes; }; // an order
  struct VM {
    int fd = -1;
    std::deque<Line> line; // orders that the way there could not take yet
    size_t sent = 0;       // bytes of the first of them that have left
    unsigned number = 0, id = 0, cores = 0, waiting = 0; // pieces that no thread has begun
    std::vector<Hold> holds; // pieces it has not answered
    unsigned drawn = 0;
    double cpu = 0, idle = 0;
    double way = 0; // seconds to it and back
    double speed = 0; // cost it gets done per second
    double did = 0, owes = 0, rested = 0; // cost done and seconds idle since `from`, cost of what it holds
    Clock::time_point from = Clock::now();
    Clock::time_point heard{}; // its last answer, or its first piece after a rest
    // It has work and says nothing: its host has taken the processors away, or the way is broken.
    bool stands() const { return !holds.empty() && since(heard) > .25; }
    bool cut = false;  // the way to it is broken, its program need not have ended
    bool lost = false; // it owes a piece far beyond its time. It counts as gone, and gets nothing, until it has answered. See overdue()
    std::vector<uint32_t> knows; // pictures it was told of
    Bytes world; // of the newest of them
  };
  struct Player {
    uint32_t id = 0;
    Next next;
    Told told;
    std::function<void()> stopped;
    std::shared_ptr<join::Player> join;
    std::vector<double> cost;  // CPU-seconds of each piece, as last measured
    unsigned most = ~0u;
    std::vector<unsigned> team; // the VMs that draw for him, if not all
    bool waits = false;  // had no picture when asked last
    bool halted = false; // until resume()
    bool hurried = false; // hurry() came after his last picture began
    uint32_t since = 0;          // his first picture of the place where he is
    std::vector<unsigned> ready; // the VMs that have drawn there
    Clock::time_point began = Clock::now(); // his last picture, or since when he has one to show and VMs that could draw it
    Clock::time_point due{}; // the next moment of his grid
    Clock::time_point look{}; // when to look for free VMs: then, and every sixtieth of a second after it
    double step = 0;         // seconds from one to the next
    double work = 0, whole = 0; // seconds that one of his pictures keeps all VMs at work, drawn by its group and drawn by all of them
    std::vector<unsigned> keeps; // the VMs that he waits for
    double beat = 0;         // the same as his pictures cost, in sixtieths
    struct Toll { // what one more VM adds to the CPU-seconds of a picture, as a part of the whole. A line through the last pictures: VMs, CPU-seconds
      double n = 0, vms = 0, cpu = 0, spread = 0, both = 0;
      void note(double v, double c) {
        const double k = std::max(1 / ++n, .03), dv = v - vms, dc = c - cpu;
        vms += k * dv, cpu += k * dc;
        spread += k * ((1 - k) * dv * dv - spread), both += k * ((1 - k) * dv * dc - both);
      }
      // Groups of one size say nothing about this. Until theirs differ it is near what 16 cores took in most places: .4 CPU-seconds.
      double each() const { return cpu > 0 ? std::clamp((both + .5 * .4) / (spread + .5) / cpu, 0., .5 / std::max(1., vms)) : 0; }
    } toll;
    double beside = .05;     // seconds that half of the pictures take at most beyond what their pieces should: the way, what every VM does first, and pieces that cost more than before
  };
  Settings set;
  std::mutex gate;
  std::map<uint32_t, Player> players;
  std::list<Shot> shots; // under way, oldest first
  double fastest = 1; // cost done per second and core by the fastest VM
  std::vector<VM *> vms;
  unsigned born = 0;
  uint32_t numbers = 0;
  Count total;
  bool later = false; // something waits for a moment
  Clock::time_point fed{}; // the last feed()

  static bool read(int fd, void *to, size_t n) {
    for (auto *p = static_cast<uint8_t *>(to); n;) {
      errno = 0;
      const ssize_t got = recv(fd, p, n, 0);
      if (got <= 0) return false;
      p += got, n -= size_t(got);
    }
    return true;
  }
  static bool barred(const Shot &s, const VM &v) { return std::find(s.barred.begin(), s.barred.end(), v.id) != s.barred.end(); }

  // An answer is overdue after so many times what was foreseen for it on this VM, and `least` seconds: the first piece at a new place takes long.
  static bool overdue(const Hold &h, double least) { return since(h.given) > std::max(least, 8 * h.takes); }
  bool may(const Player &p, const VM &v) const { return !v.lost && (p.most >= vms.size() || std::find(p.team.begin(), p.team.end(), v.id) != p.team.end()); }
  bool may(const Shot &s, const VM &v) const { return may(players.at(s.player), v); }
  static bool among(const std::vector<unsigned> &team, const VM &v) { return std::find(team.begin(), team.end(), v.id) != team.end(); }
  bool in(const Shot &s, const VM &v) const { return may(s, v) && (s.team.empty() || among(s.team, v)); }
  // The first picture of another place takes a VM up to a second, and it draws for nobody meanwhile. While others fly too, a quarter of the VMs
  // gets it ready for a player at a time, but at least two, and the rest go on for the others. How many more may begin with it now. One that is overdue
  // there makes room for the next. Whoever has had a picture in the last two seconds flies: also a page that waits for one just now.
  static uint32_t page(uint32_t player) { return player / 4; } // up to four streams of pictures belong to one page
  size_t openings(const Player &p) const {
    if (std::none_of(players.begin(), players.end(), [&](const auto &o) { return page(o.first) != page(p.id) && !o.second.halted && since(o.second.due) < 2; })) return vms.size();
    size_t busy = 0;
    for (const VM *v : vms) busy += !among(p.ready, *v) && std::any_of(v->holds.begin(), v->holds.end(), [&](const Hold &h) { return of(p, h) && !overdue(h, 1); });
    const size_t room = std::max<size_t>(2, vms.size() / 4);
    return room - std::min(busy, room);
  }
  static bool of(const Player &p, const Hold &h) { return h.player == p.id && h.picture >= p.since; } // a piece of the place where he is
  static bool begins(const Player &p, const VM &v) { return std::any_of(v.holds.begin(), v.holds.end(), [&](const Hold &h) { return of(p, h); }); }
  // It gets a place ready for somebody else.
  bool away(const Player &p, const VM &v) const {
    return std::any_of(v.holds.begin(), v.holds.end(), [&](const Hold &h) {
      const auto o = players.find(h.player);
      return page(h.player) != page(p.id) && o != players.end() && h.picture >= o->second.since && !among(o->second.ready, v);
    });
  }
  bool enters(const Player &p, const VM &v) const { return !away(p, v) && (among(p.ready, v) || begins(p, v) || openings(p)); }
  static Hold *hold(VM &v, uint32_t picture, uint16_t x, uint16_t y) {
    for (Hold &h : v.holds) if (h.picture == picture && h.x == x && h.y == y) return &h;
    return nullptr;
  }
  // No thread has begun three quarters of it, by cost.
  bool waits(const Shot &s) const {
    const auto &cost = players.at(s.player).cost;
    double open = 0, all = 0;
    for (size_t k = 0; k < s.pieces.size(); k++) all += cost[k], open += s.pieces[k].holders.empty() && !s.pieces[k].done ? cost[k] : 0;
    for (const VM *v : vms) for (const Hold &h : v->holds) if (h.waits && h.picture == s.number) open += h.cost;
    return open > .75 * all;
  }
  static void release(VM &v, const Hold *h) {
    v.waiting -= h->waits, v.owes = std::max(0., v.owes - h->cost);
    v.holds.erase(v.holds.begin() + (h - v.holds.data()));
    if (v.holds.empty()) v.owes = 0;
  }
  // Who wants few VMs keeps his as long as they are there. New ones are those that draw for the fewest others.
  void staff() {
    std::map<unsigned, unsigned> taken;
    for (VM *v : vms) if (!v->lost) taken[v->id] = 0;
    for (auto &[id, p] : players) {
      if (p.most >= vms.size()) { p.team.clear(); continue; }
      p.team.erase(std::remove_if(p.team.begin(), p.team.end(), [&](unsigned v) { return !taken.count(v); }), p.team.end());
      if (p.team.size() > p.most) p.team.resize(p.most);
      for (unsigned v : p.team) ++taken[v];
    }
    for (auto &[id, p] : players) while (p.most < vms.size() && p.team.size() < p.most) {
      const VM *best = nullptr;
      for (const VM *v : vms) if (!v->lost && !may(p, *v) && (!best || taken[v->id] < taken[best->id] || (taken[v->id] == taken[best->id] && speed(*v) > speed(*best)))) best = v;
      if (!best) break;
      p.team.push_back(best->id), ++taken[best->id];
    }
  }

  // Orders wait in a line for each VM until the way there takes them. A way that is full is no loss: only the connection itself says that a VM is gone.
  static void send(VM &v, const pieces::Order &o, const Bytes &more = {}) {
    Bytes b(sizeof o + more.size());
    std::memcpy(b.data(), &o, sizeof o);
    std::copy(more.begin(), more.end(), b.begin() + sizeof o);
    v.line.push_back({o.kind, o.picture, o.x, o.y, std::move(b)});
  }
  void post() {
    for (VM *v : vms) while (!v->line.empty()) {
      const Bytes &b = v->line.front().bytes;
      const ssize_t n = ::send(v->fd, b.data() + v->sent, b.size() - v->sent, MSG_DONTWAIT | MSG_NOSIGNAL | (v->line.size() > 1 ? MSG_MORE : 0));
      if (n < 0 && errno == EINTR) continue;
      if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
      if (n < 0) { v->cut |= errno != ECONNRESET && errno != EPIPE, v->line.clear(), v->sent = 0, shutdown(v->fd, SHUT_RDWR); break; }
      if ((v->sent += size_t(n)) == b.size()) v->line.pop_front(), v->sent = 0;
    }
  }
  // An order that has not left yet is taken back. False: it has, or a part of it.
  static bool back(VM &v, uint32_t kind, uint32_t picture, uint16_t x = 0, uint16_t y = 0) {
    for (size_t k = v.sent ? 1 : 0; k < v.line.size(); k++) {
      const Line &l = v.line[k];
      if (l.kind == kind && l.picture == picture && (kind == pieces::look || (l.x == x && l.y == y))) return v.line.erase(v.line.begin() + long(k)), true;
    }
    return false;
  }

  void give(VM &v, Shot &s, Piece &p) {
    if (std::find(v.knows.begin(), v.knows.end(), s.number) == v.knows.end()) {
      send(v, {pieces::look, s.number, 0, 0, s.view.w, s.view.h, uint32_t(s.view.state.size())}, s.view.state);
      if (v.knows.empty() || v.knows.back() < s.number) v.world.assign(s.view.state.begin(), s.view.state.begin() + long(world(s)));
      v.knows.push_back(s.number);
      if (v.knows.size() > pieces::known) v.knows.erase(v.knows.begin());
    }
    send(v, {pieces::draw, s.number, p.x, p.y, p.w, p.h, s.view.side});
    if (p.holders.empty()) --s.fresh; else ++total.twice;
    p.holders.push_back(v.id);
    Player &who = players.at(s.player);
    const double cost = who.cost[size_t(&p - s.pieces.data())];
    if (p.holders.size() == 1) p.due = Clock::now() + std::chrono::microseconds(int64_t(1e6 * takes(v, cost)));
    if (v.holds.empty()) v.heard = Clock::now();
    v.holds.push_back({s.number, s.player, p.x, p.y, true, cost, Clock::now(), takes(v, cost)}), ++v.waiting, v.owes += cost;
    ++total.given;
  }

  // At a moment of his grid: the next picture of this player, if VMs are free for it.
  void moment(Player &p) {
    double all = 0, speeds = 0;
    for (double c : p.cost) all += c;
    learn();
    // Who is free soonest comes first: what it holds, and its part of what is not given out yet.
    std::vector<std::pair<double, VM *>> free;
    for (VM *v : vms) if (may(p, *v) && !v->stands() && !away(p, *v)) free.push_back({v->owes / speed(*v), v});
    for (const Shot &s : shots) if (s.fresh) {
      const Player &his = players.at(s.player);
      const auto &cost = his.cost;
      double left = 0, pace = 0;
      for (size_t k = 0; k < s.pieces.size(); k++) if (s.pieces[k].holders.empty() && !s.pieces[k].done) left += cost[k];
      const auto draws = [&](const VM &v) { return in(s, v) && !barred(s, v) && !v.stands() && enters(his, v); };
      for (const VM *v : vms) if (draws(*v)) pace += speed(*v);
      for (auto &[t, v] : free) if (draws(*v)) t += left / pace;
    }
    // Pages show 60 pictures a second. Only starts whole sixtieths apart move evenly there.
    const auto slot = [&] { return p.due + std::chrono::microseconds(int64_t(1e6 / 60 * (std::floor(60 * since(p.due)) + 1))); };
    const bool early = Clock::now() < p.due; // all his pictures are whole before the next one is due
    p.look = early ? p.due : slot();
    std::sort(free.begin(), free.end());
    size_t open = openings(p);
    std::erase_if(free, [&](const auto &f) { return !among(p.ready, *f.second) && !begins(p, *f.second) && !(open && open--); });
    p.keeps.clear();
    if (free.empty()) return;
    for (const auto &f : free) speeds += speed(*f.second);
    // The VMs draw in groups, each one picture at a time. What a page shows is as old as the picture took, and half the time to the next one more.
    // The most pictures that keep that near what all VMs reach as one group. A picture costs every VM something, and the rest once.
    const double each = all * p.toll.each(), once = all - each * p.toll.vms, pace = speeds / double(free.size());
    const auto needs = [&](size_t n) { return (once + each * double(n)) / (double(n) * pace) + p.beside; };
    // The last tile and a piece still on its way to the gateway make a picture
    // later without keeping the other VMs busy. Those VMs can already begin
    // the next picture. Account for that when spacing starts, but count the
    // entire delay when choosing a group that keeps the picture recent.
    // When views compete for the same VMs, those spare slots belong to
    // the other views. Keep the full cost in the shared budget.
    const bool alone = players.size() == 1;
    // A worker normally reports the beginning of each piece. Fall back
    // to the usual pacing while any busy worker misses several refreshes.
    const bool waiting = alone && std::any_of(vms.begin(), vms.end(), [&](const VM *v) {
      return !v->holds.empty() && since(v->heard) > .06 + 2 * v->way;
    });
    const double spare = alone ? (waiting ? .5 : 1.) * std::min(p.beside, set.more) : 0;
    const auto service = [&](size_t n) { return needs(n) - spare; };
    // Everybody's pictures together take the time of all VMs. Of a view that costs more there are a little fewer.
    const auto work = [&](size_t n) { return service(n) * double(n) / double(vms.size()); };
    const auto step = [&](size_t n, double Player::*theirs) {
      double all = work(n);
      for (const auto &[id, o] : players) if (id != p.id && !o.waits && o.*theirs > 0) all += o.*theirs * std::pow(work(n) / (o.*theirs), .25);
      return std::max({1. / 60, service(n) / double(free.size() / n), all});
    };
    size_t n = free.size();
    const double one = needs(n) + step(n, &Player::whole) / 2;
    p.whole = work(n);
    // With several views leave at most two refreshes of extra latency
    // for the smaller groups that share the VMs.
    const double extra = alone ? set.more : std::min(.033, set.more);
    for (size_t k = n; --k;) if (needs(k) + step(k, &Player::work) / 2 <= one + extra && step(k, &Player::work) < step(n, &Player::work)) n = k;
    p.work = work(n);
    const double wide = std::min(60., 60 * step(n, &Player::work)); // he looks again after a second at the latest
    if (early) { // only when they have become much cheaper does it start sooner: small changes would make him fly unevenly
      if (wide > (alone ? 45 : 30) * p.step) return;
      const double sooner = std::ceil(wide - .1) / 60;
      p.look = p.due -= std::chrono::microseconds(int64_t(1e6 * (p.step - sooner)));
      p.beat = wide, p.step = sooner;
      if (Clock::now() < p.due) return;
      p.look = slot();
    }
    // What somebody waits for who was due before is not for this one.
    for (const auto &[id, o] : players) if (id != p.id && !o.waits && o.due < p.due)
      free.erase(std::remove_if(free.begin(), free.end(), [&](const auto &f) { return among(o.keeps, *f.second); }), free.end());
    for (size_t k = 0; k < std::min(n, free.size()); k++) p.keeps.push_back(free[k].second->id);
    if (free.size() < n) return;
    // The pictures before must be nearly done there: a VM draws at two side by side in the same time as one after the other, and both come late.
    double busy = 0, draws = 0, fast = 0;
    for (size_t k = 0; k < n; k++) busy += free[k].first / double(n), draws += free[k].first * speed(*free[k].second), fast += speed(*free[k].second);
    // The last answers can still be in transit while the VMs have no work.
    // Let idle VMs fetch the next camera while other VMs finish their
    // last pieces. Each VM still draws only one camera at a time.
    const double overlap = alone && !waiting ? std::min(.22, 2.2 * set.busy) : set.busy;
    const double lead = alone ? std::min({2 * overlap * p.beside, set.more, 1. / 60}) : 0;
    if (busy > overlap * needs(n) + lead) return;
    // Do not queue a third camera for a large group while an earlier
    // camera still waits on a slow reply.
    // A very fast view can have more than two small independent groups.
    if (alone && shots.size() >= 2 && n >= vms.size() / 4 && (waiting || p.work > .035)) return;
    p.beat = p.beat && wide > .5 * p.beat ? .7 * p.beat + .3 * wide : wide;
    // A single view can try the nearest refresh. With other views round
    // up, so one player cannot use the slack of all the others.
    const double now = 60 * p.step;
    if (alone) {
      if (p.beat > now + .55 || p.beat < now - .55) p.step = std::round(p.beat) / 60;
    } else if (p.beat > now + .1 || p.beat < now - 1.1) p.step = std::ceil(p.beat - .1) / 60;
    p.look = p.due = p.look + std::chrono::microseconds(int64_t(1e6 * (p.step - 1. / 60)));
    draws = (draws + once + each * double(n)) / fast;
    start(p, std::exchange(p.keeps, {}), draws);
  }
  // No sample square can straddle a worker boundary. Maintain the
  // worker's 16-column and even-row constraints as well.
  unsigned pieceHeight(const View &v) const {
    const unsigned step = v.side == 3 ? 6 : v.side == 4 ? 4 : 2;
    return (set.high + step - 1) / step * step;
  }
  void start(Player &p, std::vector<unsigned> team, double draws) {
    Shot s;
    s.number = ++numbers, s.player = p.id, s.team = std::move(team), s.draws = draws;
    if (!p.next(s.view, s.number)) { p.waits = true; return; }
    s.urgent = std::exchange(p.hurried, false);
    s.sum = pieces::sum(s.view.state.data(), s.view.state.size());
    s.began = p.began = Clock::now();
    const unsigned wide = s.view.side == 3 ? (set.wide + 47) / 48 * 48 : set.wide;
    const unsigned high = pieceHeight(s.view);
    // No piece is narrower or lower than 32: the one before takes the rest.
    const auto cut = [](unsigned all, unsigned step, unsigned at) { return all - at < step + 32 ? all - at : step; };
    for (unsigned y = 0, h; y < s.view.h; y += h) {
      h = cut(s.view.h, high, y);
      for (unsigned x = 0, w; x < s.view.w; x += w) {
        w = cut(s.view.w, wide, x);
        s.pieces.push_back({uint16_t(x), uint16_t(y), uint16_t(w), uint16_t(h), {}});
      }
    }
    // Keep each VM close to a rectangle. Walk down one column and up
    // the next, turning back at the edge for the next third of the picture.
    // The order stays fixed as VMs join and leave, so costs keep their places.
    const unsigned cols = (s.view.w + wide - 1) / wide;
    const unsigned rows = ((s.view.h + high - 1) / high + 2) / 3;
    const auto index = [&](const Piece &p) {
      const unsigned x = p.x / wide, y = p.y / high, band = y / rows;
      const unsigned col = band % 2 ? cols - 1 - x : x;
      return (band * cols + col) * rows + (col % 2 ? rows - 1 - y % rows : y % rows);
    };
    std::sort(s.pieces.begin(), s.pieces.end(), [&](const Piece &a, const Piece &b) { return index(a) < index(b); });
    s.fresh = s.left = unsigned(s.pieces.size());
    // The outstanding frames of a stream share a single cost map. Never
    // index a new grid with the coordinates of the old one.
    if (p.cost.size() != s.pieces.size()) {
      if (!p.cost.empty()) quit(p.id);
      p.cost.assign(s.pieces.size(), .01);
    }
    runs(s, p.cost);
    join::Head h{};
    h.quality = s.view.quality, h.player = p.id, h.picture = s.number, h.w = s.view.w, h.h = s.view.h, h.left = s.view.still, h.top = s.view.percent;
    p.join->begin(h, s.view.at);
    shots.push_back(std::move(s));
  }

  // Cost a VM gets done per second. Nobody is written off: one that has shown nothing yet counts like the fastest, a slow one at least a tenth of that.
  double speed(const VM &v) const { return v.cores * (v.speed ? std::max(v.speed / v.cores, .1 * fastest) : fastest); }
  // Seconds until this VM would be done with a piece that it gets now.
  double takes(const VM &v, double cost) const { return (v.owes + cost) / speed(v); }
  // Everybody else has done the rest of the picture long before this VM is done with one more piece of it.
  bool last(const Shot &s, const VM &v) const {
    const auto &cost = players.at(s.player).cost;
    double left = 0, others = 0;
    unsigned n = 0;
    for (size_t k = 0; k < s.pieces.size(); k++) if (s.pieces[k].holders.empty() && !s.pieces[k].done) left += cost[k], ++n;
    for (const VM *m : vms) if (m != &v && in(s, *m)) left += m->owes, others += speed(*m);
    return others > speed(v) && n && takes(v, left / double(s.pieces.size())) > 1.5 * left / others;
  }

  // The oldest picture with pieces that nobody has got, for this VM.
  Shot *shot(const VM &v) {
    for (Shot &s : shots) if (s.fresh && in(s, v) && !barred(s, v) && enters(players.at(s.player), v) && !last(s, v)) return &s;
    return nullptr;
  }
  // A VM's world only goes forward: it can still draw this picture if it has had none of a newer world.
  static bool reaches(const VM &v, const Shot &s) {
    return v.knows.empty() || v.knows.back() <= s.number || (v.world.size() == world(s) && !std::memcmp(v.world.data(), s.view.state.data(), v.world.size()));
  }
  static size_t world(const Shot &s) { return s.view.state.size() - std::min(s.view.state.size(), pieces::own); }

  // How fast every VM is, from the last half second in which it had work.
  void learn() {
    for (VM *v : vms) {
      if (const double t = since(v->from); t > .5) {
        // Who had nothing to do has not become slow.
        const double now = v->did / std::max(.1 * t, t - v->rested / v->cores);
        if (now > 0) v->speed = v->speed ? .5 * (v->speed + now) : now;
        v->did = v->rested = 0, v->from = Clock::now();
      }
    }
    double best = 0;
    for (const VM *v : vms) best = std::max(best, v->speed / v->cores);
    if (best > 0) fastest = best;
  }

  // Workers build a chart of terrain along directions in the observer's tangent
  // plane. For a zoomed detector, give each worker neighbouring directions.
  // Leave the pieces themselves in screen order. Their cost histories stay
  // at the same screen coordinates when the camera rolls or turns.
  static std::vector<std::pair<double, size_t>> bearings(const Shot &s) {
    static_assert(sizeof(Camera) == pieces::camera);
    const auto &v = s.view;
    if (v.state.size() < sizeof(Camera) || !v.h) return {};
    Camera c;
    std::memcpy(&c, v.state.data() + v.state.size() - sizeof(Camera), sizeof(Camera));
    if (c.nearBody != 0 || c.w != v.w || c.h != v.h ||
        !(c.tanHalf > 0 && 1024. * 2.52 * c.tanHalf < v.h)) return {};
    const auto *e = c.nearEye;
    const double r = std::hypot(e[0], e[1], e[2]);
    if (!(r > 0 && r <= ::world[0].radius + .182)) return {};
    const double x = e[0] / r, y = e[1] / r, z = e[2] / r;
    const auto vertical = [&](Vec a) { return x * a.x + y * a.y + z * a.z; };
    const Vec f = c.forward;
    const double h = vertical(f);
    const auto ahead = [&](Vec a) { return double(f.x) * a.x + double(f.y) * a.y + double(f.z) * a.z - h * vertical(a); };
    const auto side = [&](Vec a) {
      return (y * f.z - z * f.y) * a.x + (z * f.x - x * f.z) * a.y + (x * f.y - y * f.x) * a.z;
    };
    const double base = ahead(f), fx = ahead(c.right), fy = ahead(c.up), sx = side(c.right), sy = side(c.up);
    const double scale = double(c.tanHalf) / v.h;
    // A detector that straddles the vertical has no continuous forward arc.
    // The projected dot product is affine, so its minimum is at a corner.
    if (!(base > scale * (v.w * std::abs(fx) + v.h * std::abs(fy)))) return {};
    std::vector<std::pair<double, size_t>> order;
    order.reserve(s.pieces.size());
    for (size_t i = 0; i < s.pieces.size(); ++i) {
      const auto &p = s.pieces[i];
      const double u = (2 * p.x + p.w - v.w) * scale, t = (v.h - 2 * p.y - p.h) * scale;
      const double a = std::atan2(sx * u + sy * t, base + fx * u + fy * t);
      if (!std::isfinite(a)) return {};
      order.emplace_back(a, i);
    }
    std::sort(order.begin(), order.end());
    return order;
  }

  // Gives every VM its run. VMs stay in the order in which they came, so each finds itself about where it was in the picture before.
  void runs(Shot &s, const std::vector<double> &cost) {
    const auto order = bearings(s);
    s.rank.resize(order.size());
    for (size_t i = 0; i < order.size(); ++i) s.rank[order[i].second] = i;
    const auto index = [&](size_t i) { return order.empty() ? i : order[i].second; };
    double all = 0, speeds = 0, at = 0, end = 0;
    for (double c : cost) all += c;
    for (const VM *v : vms) if (in(s, *v)) speeds += speed(*v);
    size_t k = 0;
    unsigned some = 0;
    for (VM *v : vms) {
      if (!in(s, *v)) continue;
      some = v->id;
      end += all * speed(*v) / speeds;
      while (k < s.pieces.size() && at + .5 * cost[index(k)] < end) {
        const size_t i = index(k++);
        s.pieces[i].run = v->id, at += cost[i];
      }
    }
    for (; k < s.pieces.size(); k++) s.pieces[index(k)].run = some;
  }

  // Reserve neighbouring directions only for the newest picture. Once a
  // newer one exists, keep the original rescue and assignment rules.
  // A worker sent a newer world may no longer be able to draw this one.
  bool local(const Shot &s) const {
    return players.size() == 1 && !s.rank.empty() && &s == &shots.back();
  }

  // A VM still reporting this picture can usually finish its own chart
  // sooner than a distant worker could construct it. Use the same timeout
  // as moment(). A lost order must always be eligible for rescue.
  bool reporting(const Shot &s, unsigned id) const {
    if (since(s.began) >= 1) return false;
    for (const VM *m : vms) if (m->id == id)
      return in(s, *m) && !barred(s, *m) && since(m->heard) < .06 + 2 * m->way &&
             std::any_of(m->holds.begin(), m->holds.end(), [&](const Hold &h) { return h.picture == s.number; });
    return false;
  }

  Piece *fresh(const VM &v, Shot &s) {
    const auto &cost = players.at(s.player).cost;
    // Usually this VM still has pieces of its own. Count other VMs' work
    // only when it is about to take some.
    // Put the costliest piece near the front of a lone player's run.
    // Other VMs can help it while there is still work for everyone.
    Piece *best = nullptr;
    for (Piece &p : s.pieces) if (p.run == v.id && p.holders.empty() && !p.done) {
      if (players.size() != 1) return &p;
      if (!best || cost[size_t(&p - s.pieces.data())] > cost[size_t(best - s.pieces.data())]) best = &p;
    }
    if (best) return best;
    if (local(s)) {
      // The next column of directions can share a chart already under
      // construction. Borrow from the nearest edge of the original run.
      // Keep that edge fixed so borrowing cannot walk across the picture.
      const size_t high = pieceHeight(s.view), column = (s.view.h + high - 1) / high;
      const size_t count = s.rank.size();
      size_t lo = count, hi = 0, nearest = count;
      for (size_t k = 0; k < count; ++k) if (s.pieces[k].run == v.id) {
        lo = std::min(lo, s.rank[k]);
        hi = std::max(hi, s.rank[k]);
      }
      for (size_t k = 0; k < count; ++k) {
        Piece &p = s.pieces[k];
        if (!p.holders.empty() || p.done) continue;
        const size_t i = s.rank[k], gap = lo == count ? count : i < lo ? lo - i : i > hi ? i - hi : 0;
        if (best && gap >= nearest) continue;
        if (gap > column && reporting(s, p.run)) continue;
        best = &p;
        nearest = gap;
      }
      return best;
    }
    std::map<unsigned, double> left;
    for (size_t k = 0; k < s.pieces.size(); k++) {
      const Piece &p = s.pieces[k];
      if (!p.holders.empty() || p.done) continue;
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

  // What waits there lasts at least until an answer to "this one is begun" has come back: VMs may stand far from here.
  bool full(const VM &v) const {
    double cost = 0;
    for (const Hold &h : v.holds) if (h.waits) cost += h.cost;
    // Limit orders that another VM could otherwise take sooner. Always
    // cover the round trip, including when a VM is far from the gateway.
    const double ahead = players.size() == 1 ? .5 * set.ahead : set.ahead;
    return v.waiting >= ahead * v.cores && cost >= 1.2 * v.way * speed(v);
  }

  bool silent(const std::vector<unsigned> &ids) const {
    return std::all_of(ids.begin(), ids.end(), [&](unsigned id) { return std::any_of(vms.begin(), vms.end(), [&](const VM *m) { return m->id == id && m->stands(); }); });
  }

  // Which VMs count as gone now. holds has the oldest first.
  void lose() {
    bool news = false;
    for (VM *v : vms) if (const bool lost = !v->holds.empty() && overdue(v->holds.front(), 4); lost != v->lost) v->lost = lost, news = true;
    if (news) staff();
  }
  // Some piece of it waits for a VM, and of those that are there none can draw it any more.
  bool hopeless(const Shot &s) const {
    const size_t gone = size_t(std::count_if(vms.begin(), vms.end(), [](const VM *v) { return v->lost; }));
    if ((!s.fresh && !gone) || gone == vms.size() || std::any_of(vms.begin(), vms.end(), [&](const VM *v) { return may(s, *v) && !barred(s, *v) && (s.fresh || reaches(*v, s)); })) return false;
    const auto there = [&](unsigned id) { return std::any_of(vms.begin(), vms.end(), [&](const VM *v) { return v->id == id && !v->lost; }); };
    return s.fresh || std::any_of(s.pieces.begin(), s.pieces.end(), [&](const Piece &p) { return !p.done && std::none_of(p.holders.begin(), p.holders.end(), there); });
  }
  // An idle VM can finish a late frame even if it wasn't in its original
  // group. Prefer genuinely missing work to racing a piece already in flight.
  // Never send an older world to a VM that has already advanced past it.
  bool lend(VM &v) {
    if (!v.holds.empty() || v.lost) return false;
    for (auto &s : shots) {
      if (since(s.began) < .5 || !may(s, v) || barred(s, v) || !reaches(v, s)) continue;
      auto &p = players.at(s.player);
      if (p.halted || !enters(p, v)) continue;
      if (s.fresh) {
        for (auto &piece : s.pieces) if (!piece.done && piece.holders.empty()) {
          give(v, s, piece);
          return true;
        }
      }
      // A stale speed estimate can make the predicted due time arbitrarily
      // late. After one second without an answer, lend an independent copy
      // to a free worker. A stalled copy can still be rescued by again().
      if (since(s.began) < 1.) continue;
      for (auto &piece : s.pieces) if (!piece.done && piece.holders.size() == 1) {
        const auto id = piece.holders.front();
        if (id == v.id) continue;
        const auto it = std::find_if(vms.begin(), vms.end(), [&](const VM *q) { return q->id == id; });
        const Hold *order = it == vms.end() ? nullptr : hold(**it, s.number, piece.x, piece.y);
        if (order && since(order->given) < 1.) continue;
        give(v, s, piece);
        return true;
      }
    }
    return false;
  }

  // A slow frame and a blocked start need different treatment. In particular
  // never throw away the first 254 pieces because the last one needed longer
  // than the watchdog. The timer may run again before it finishes.
  void unstick() {
    for (auto &[id, p] : players) {
      if (p.waits || p.halted || since(p.began) < 2.) continue;
      std::vector<unsigned> idle;
      size_t open = openings(p);
      for (auto *v : vms) if (may(p, *v) && v->holds.empty()) {
        if (!among(p.ready, *v)) {
          if (!open) continue;
          --open;
        }
        idle.push_back(v->id);
      }
      if (idle.empty()) continue;
      size_t count = 0;
      unsigned left = 0, fresh = 0;
      bool reachable = false;
      auto replace = shots.end();
      for (auto s = shots.begin(); s != shots.end(); ++s) if (s->player == id) {
        ++count;
        left += s->left;
        fresh += s->fresh;
        if (replace == shots.end() || s->left > replace->left) replace = s;
        for (auto *v : vms) if (among(idle, *v) && !barred(*s, *v) && reaches(*v, *s)) reachable = true;
      }
      const auto now = Clock::now();
      ++total.stuck;
      fprintf(stderr, "Dealer: stream %u waits %.2f s, %zu idle, %zu frames pending, %u missing, %u unassigned\n",
              id, since(p.began), idle.size(), count, left, fresh);
      p.began = now;
      // Preserve current orders and their cost map. While they finish, give
      // the latest camera to idle workers directly, outside the pacing model.
      // Keep at most one such successor. A whole successor retires its older
      // frame through the ordinary display deadline.
      if (count >= 2) {
        // If all idle workers have moved past both worlds, a loan
        // cannot help. Preserve the most complete picture and make
        // space for one view that the workers can actually draw.
        if (reachable) continue;
        finish(replace);
      }
      if (!count) {
        p.cost.clear();
        p.toll = {};
        p.work = p.whole = p.beat = p.step = 0;
      }
      p.keeps.clear();
      p.look = p.due = now + std::chrono::milliseconds(17);
      start(p, std::move(idle), 0);
    }
  }

  // All who have this piece are beyond their time with it.
  bool overdue(const Shot &s, const Piece &p) const {
    return std::all_of(p.holders.begin(), p.holders.end(), [&](unsigned id) {
      const auto v = std::find_if(vms.begin(), vms.end(), [&](const VM *m) { return m->id == id; });
      const Hold *h = v == vms.end() ? nullptr : hold(**v, s.number, p.x, p.y);
      return !h || overdue(*h, 1);
    });
  }

  // Everybody who has little left gets more: first a piece that comes late elsewhere, then a new one.
  void feed() {
    later = false, fed = Clock::now();
    overtaken();
    lose();
    unstick();
    // Nobody of its group says anything or can still draw it: all others may.
    for (Shot &s : shots) if (!s.team.empty() && std::none_of(vms.begin(), vms.end(), [&](const VM *v) { return in(s, *v) && !v->stands() && !barred(s, *v); })) s.team.clear();
    for (auto s = shots.begin(); s != shots.end();) s = hopeless(*s) ? finish(s) : std::next(s);
    // Who has waited longest comes first.
    std::vector<Player *> turn;
    for (auto &[id, p] : players) if (!p.waits && Clock::now() >= p.look) turn.push_back(&p);
    std::sort(turn.begin(), turn.end(), [](const Player *a, const Player *b) { return a->due < b->due; });
    for (Player *p : turn) moment(*p);
    // All decisions here are made under the same lock. No answer can change
    // who has fallen silent while this batch of orders is put together.
    const bool quiet = std::any_of(vms.begin(), vms.end(), [](const VM *v) { return v->stands(); });
    for (bool any = true; any;) {
      any = false;
      std::vector<VM *> order = vms;
      std::sort(order.begin(), order.end(), [](const VM *a, const VM *b) { return a->waiting * b->cores < b->waiting * a->cores; });
      for (VM *v : order) {
        if (full(*v)) continue;
        if (again(*v, false, quiet)) { any = true; continue; }
        Shot *s = shot(*v);
        if (!s) continue;
        if (Piece *p = fresh(*v, *s)) give(*v, *s, *p), any = true;
      }
    }
    // A VM with no work can help even outside its group when a piece comes late.
    for (VM *v : vms) if (v->holds.empty() && !lend(*v)) again(*v, true, quiet);
    post();
  }
  void unask(const Shot &s, const Piece &p) {
    for (unsigned id : p.holders) for (VM *m : vms) if (m->id == id) {
      if (!back(*m, pieces::draw, s.number, p.x, p.y)) send(*m, {pieces::forget, s.number, p.x, p.y, p.w, p.h, 0});
      else if (const Hold *h = hold(*m, s.number, p.x, p.y)) release(*m, h);
    }
  }
  // Nobody has to draw this picture any more: it is whole, or given up.
  std::list<Shot>::iterator finish(std::list<Shot>::iterator s) {
    for (const Piece &p : s->pieces) if (!p.done) unask(*s, p);
    for (VM *m : vms) if (back(*m, pieces::look, s->number)) m->knows.erase(std::remove(m->knows.begin(), m->knows.end(), s->number), m->knows.end());
    if (s->left) players.at(s->player).join->drop(s->number), ++total.dropped;
    return shots.erase(s);
  }
  void quit(uint32_t player) {
    for (auto s = shots.begin(); s != shots.end();) s = s->player == player ? finish(s) : std::next(s);
  }
  // A newer picture of the same player is due: this one comes too late.
  void overtaken() {
    for (auto s = shots.begin(); s != shots.end();) {
      if (s->until == Clock::time_point{}) { ++s; continue; }
      if (Clock::now() < s->until) { later = true, ++s; continue; }
      s = finish(s);
    }
  }
  // Once more the piece that would come last of the oldest picture, if this VM is clearly faster. idle: it has nothing else to do.
  bool again(VM &v, bool idle, bool quiet) {
    for (Shot &s : shots) {
      if (s.fresh && !idle) return false;
      const bool alone = players.size() == 1;
      // Use this VM for fresh work before repeating a piece that is still
      // on schedule. A silent VM or a lost order still has priority.
      if (alone && !quiet && !idle && std::any_of(shots.begin(), shots.end(), [&](const Shot &later) {
        return s.number < later.number && later.fresh && in(later, v) && !barred(later, v);
      })) return false;
      if (barred(s, v) || !(idle ? may(s, v) && reaches(v, s) : in(s, v)) || !enters(players.at(s.player), v)) continue;
      // Keep a VM outside the group ready for a fresh picture. Only send it
      // the old camera to rescue a piece that is really late or has stalled.
      const bool outside = idle && players.size() == 1 && !in(s, v);
      const auto &cost = players.at(s.player).cost;
      Piece *late = nullptr;
      double theirs = 0;
      const auto now = Clock::now();
      const bool old = now - s.began > std::chrono::seconds(1);
      if (outside && !quiet && !old && now - s.began < std::chrono::duration<double>(set.more)) continue;
      for (Piece &p : s.pieces) {
        if (p.done || p.holders.empty() || std::find(p.holders.begin(), p.holders.end(), v.id) != p.holders.end()) continue;
        // One that is late already takes as long again as it is late. From VMs that say nothing it may never come.
        const double dt = std::chrono::duration<double>(now - p.due).count();
        const bool stalled = (quiet && silent(p.holders)) || (old && dt > 0 && overdue(s, p));
        if (outside && !stalled && dt < set.more) continue;
        if (local(s) && !stalled &&
            std::any_of(p.holders.begin(), p.holders.end(), [&](unsigned id) { return reporting(s, id); })) continue;
        if (alone && !stalled && dt < -.003) continue;
        const double left = stalled ? 1e9 : p.holders.size() > 1 ? 0 : std::abs(dt);
        if (left > theirs) theirs = left, late = &p;
      }
      // A piece just given to a VM of the same speed is left alone.
      const double margin = alone ? 2.25 : 1;
      if (!late || theirs < margin * (idle ? 1 : 2) * takes(v, cost[size_t(late - s.pieces.data())])) continue;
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
      v.rested += a.idle * 1e-6;
      if (const Hold *had = hold(v, a.picture, a.x, a.y)) {
        if (a.size) v.did += had->cost; // also when another VM was first
        if (const auto s = std::find_if(shots.begin(), shots.end(), [&](const Shot &x) { return x.number == a.picture; }); a.size && (s == shots.end() || std::any_of(s->pieces.begin(), s->pieces.end(), [&](const Piece &x) { return x.x == a.x && x.y == a.y && x.done; }))) ++total.late;
        release(v, had);
      }
      const auto s = std::find_if(shots.begin(), shots.end(), [&](const Shot &x) { return x.number == a.picture; });
      if (s != shots.end()) {
        s->cpu += a.cpu * 1e-6;
        const auto p = std::find_if(s->pieces.begin(), s->pieces.end(), [&](const Piece &x) { return x.x == a.x && x.y == a.y; });
        if (p != s->pieces.end() && !p->done) {
          p->holders.erase(std::remove(p->holders.begin(), p->holders.end(), v.id), p->holders.end());
          const bool wrong = a.size && (a.view != s->sum || a.w != p->w || a.h != p->h);
          if (!a.size || wrong) {
            ++(wrong ? total.wrong : total.refused), s->barred.push_back(v.id);
            if (p->holders.empty()) ++s->fresh;
            const auto nobody = [&] { return std::all_of(vms.begin(), vms.end(), [&](const VM *m) { return barred(*s, *m) || !in(*s, *m); }); };
            if (nobody()) s->team.clear();
            // Nobody has this world any more: the picture is not shown.
            if (nobody()) finish(s);
          }
          else {
            unask(*s, *p);
            p->done = true;
            s->areas.push_back({p->x, p->y, p->w, p->h, v.number, a.cpu});
            Player &who = players.at(s->player);
            if (a.picture >= who.since && !among(who.ready, v)) who.ready.push_back(v.id);
            double &cost = who.cost[size_t(p - s->pieces.begin())];
            // The clock of a thread runs on while strangers have its core. The fastest VM tells what a piece really costs.
            p->cost = a.cpu * 1e-6 * speed(v) / v.cores / fastest;
            s->thought += cost, s->took += p->cost;
            cost = .5 * (cost + p->cost);
            to = who.join;
            h.kind = join::Piece, h.player = who.id, h.picture = s->number, h.x = p->x, h.y = p->y, h.w = p->w, h.h = p->h;
            if (!--s->left) {
              ++total.pictures;
              if (who.told) who.told(s->number, since(s->began), s->cpu, s->areas);
              std::set<uint32_t> drew;
              for (const Area &x : s->areas) drew.insert(x.vm);
              // Much cheaper than thought: the view is another one, or every VM is through with what it does once at a new place. What was before says nothing any more.
              if (s->took < .5 * s->thought) {
                who.toll = {};
                for (size_t k = 0; k < s->pieces.size(); k++) who.cost[k] = s->pieces[k].cost;
              }
              who.toll.note(double(drew.size()), s->cpu);
              who.beside = std::clamp(who.beside + (since(s->began) - s->draws > who.beside ? .005 : -.005), 0., .3);
              const auto due = s->view.at + std::chrono::microseconds(int64_t(1e6 * who.join->after()));
              for (Shot &o : shots) if (o.player == s->player && o.number < s->number && (o.until == Clock::time_point{} || due < o.until)) o.until = due;
              finish(s);
              if (std::none_of(shots.begin(), shots.end(), [&](const Shot &o) { return o.player == who.id; })) who.look = std::min(who.look, Clock::now());
            }
          }
        }
      }
      feed();
    }
    if (to && !to->put(h, body)) { std::lock_guard l(gate); ++total.wrong; }
  }
};
} // namespace deal
