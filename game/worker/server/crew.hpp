// All threads of a drawing VM. ask() lays down pieces of pictures. Every thread draws a piece of its own, tile by tile. Tiles side by side need
// the same strip of the ground, and threads that need the same strip wait for each other. Only when all pieces are begun do threads share one,
// so none is idle while a tile waits.
// The renderer keeps tables for one camera and one state of the world. So the crew changes to the next picture when the last tile of the one
// before is done, and only then the world may move.
#pragma once
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <ctime>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace crew {
constexpr unsigned wide = 32, high = 8; // the smallest tile, up to four side by side go to one thread

// Picture needs a number. Light collects what a piece shines into the lens.
template <class Picture, class Light> class Crew {
public:
  using Shown = std::shared_ptr<const Picture>;
  struct Piece {
    Shown of;
    unsigned x, y, w, h, next = 0, left = 0;
    bool drawn = true;
    int64_t cpu = 0, idle = 0; // us
    std::unique_ptr<uint8_t[]> rgb;
    unsigned side = 0;
    std::unique_ptr<float[]> depth;
    Light light;
    unsigned across() const { return (w + wide - 1) / wide; }
    unsigned tiles() const { return across() * ((h + high - 1) / high); }
  };
  struct Work {
    std::function<bool(const Picture &)> turn; // nobody draws: bring the world and the tables to this picture. False: it cannot be drawn any more
    std::function<void(Piece &, unsigned x0, unsigned x1, unsigned y0, unsigned y1)> tile; // places in the picture
    std::function<void(const Piece &)> begun; // a thread has it now
    std::function<void(Piece &)> done; // on the thread that drew the last tile
  };

  Crew(unsigned threads, Work w) : work(std::move(w)), took(threads) {
    for (unsigned k = 0; k < threads; k++) hands.emplace_back([this, k] { hand(!k, took[k]); });
  }
  ~Crew() {
    { std::lock_guard l(gate); over = true; }
    wake.notify_all();
    for (auto &t : hands) t.join();
  }
  void ask(Shown p, unsigned x, unsigned y, unsigned w, unsigned h, unsigned side = 0) {
    auto a = std::make_shared<Piece>();
    a->of = std::move(p), a->x = x, a->y = y, a->w = w, a->h = h, a->left = a->tiles();
    a->rgb.reset(new uint8_t[size_t(w) * h * 3]);
    if (side) {
      a->side = side;
      a->depth = std::make_unique<float[]>(size_t(w) * h);
    }
    a->light.reset(int(x), int(y), int(w), int(h));
    {
      std::lock_guard l(gate);
      // Pieces of one picture stay together, else in the order of asking: every change of picture costs a moment in which nobody draws.
      auto at = std::find_if(line.rbegin(), line.rend(), [&](const auto &b) { return b->of->number == a->of->number; });
      if (at == line.rend()) at = line.rbegin();
      line.insert(at.base(), std::move(a));
    }
    wake.notify_all();
  }
  // Somebody else was faster. The tiles that nobody took are not drawn. True: nobody had begun, so there will be no done().
  bool forget(uint32_t picture, unsigned x, unsigned y) {
    std::lock_guard l(gate);
    for (auto a = line.begin(); a != line.end(); ++a) {
      Piece &p = **a;
      if (p.of->number != picture || p.x != x || p.y != y) continue;
      if (p.next) return p.drawn = false;
      line.erase(a);
      return true;
    }
    return false;
  }
  // The connection is gone, and with it all that was asked. Returns when nobody draws any more.
  void clear() {
    std::unique_lock l(gate);
    line.clear();
    wake.wait(l, [&] { return !busy && !packing; });
    at.reset();
  }

  // Does `what` while nobody draws and nothing waits to be drawn. False: there is work, nothing was done.
  bool rest(const std::function<void()> &what) {
    std::unique_lock l(gate);
    if (busy || !line.empty()) return false;
    busy = 1, at.reset();
    l.unlock();
    what();
    l.lock();
    busy = 0;
    wake.notify_all();
    return true;
  }
  // Seconds since the tile was taken that is being drawn for the longest time, or the change to the next picture begun.
  double longest() {
    std::lock_guard l(gate);
    int64_t first = 0;
    for (const int64_t t : took) if (t && (!first || t < first)) first = t;
    return first ? double(clock(CLOCK_MONOTONIC) - first) * 1e-6 : 0;
  }

private:
  Work work;
  std::mutex gate;
  std::condition_variable wake;
  std::deque<std::shared_ptr<Piece>> line; // pieces with tiles that nobody took
  Shown at;          // the picture that the renderer's tables are for
  bool good = false; // it can be drawn
  unsigned busy = 0, packing = 0; // threads
  int64_t idle = 0;
  bool over = false;
  std::vector<int64_t> took; // of each thread: since when it draws, 0: it does not
  std::vector<std::thread> hands;

  static int64_t clock(clockid_t c) { timespec t; clock_gettime(c, &t); return t.tv_sec * 1000000ll + t.tv_nsec / 1000; }

  // Of the pieces of this picture: the one that the thread has, else one that nobody has, else the one with the most tiles left.
  auto pick(const Piece *mine) {
    auto best = line.begin();
    for (auto a = line.begin(); a != line.end() && (*a)->of == at; ++a) {
      if (a->get() == mine) return a;
      if ((*best)->next && (!(*a)->next || (*a)->tiles() - (*a)->next > (*best)->tiles() - (*best)->next)) best = a;
    }
    return best;
  }

  // Share the setup of a strip while there is plenty of work. As the picture ends,
  // leave the last strips small so more threads help with the slowest piece.
  unsigned span(const Piece &a, unsigned k) const {
    size_t waiting = 0;
    for (const auto &p : line) {
      if (p->of != at) break;
      waiting += p->tiles() - p->next;
      if (waiting > 5 * hands.size()) break;
    }
    const unsigned n = waiting > 5 * hands.size() ? 4 : waiting > 2 * hands.size() ? 2 : 1;
    return std::min(n, a.across() - k % a.across());
  }

  // turns: changes to the next picture. Always the same thread does, for each that ever did would keep a team of its own for it.
  void hand(bool turns, int64_t &since) {
    std::shared_ptr<Piece> mine;
    std::unique_lock l(gate);
    for (;;) {
      if (turns && !over && !line.empty() && line.front()->of != at && !busy) {
        const Shown p = line.front()->of;
        busy = 1, at.reset(); // so nobody begins a tile meanwhile, also not of the picture before
        since = clock(CLOCK_MONOTONIC);
        l.unlock();
        const bool ok = work.turn(*p);
        l.lock();
        since = 0, busy = 0, at = p, good = ok;
        wake.notify_all();
        continue; // its pieces may have been taken back meanwhile, and nobody else changes to the next picture
      }
      if (over) return;
      if (line.empty() || line.front()->of != at) {
        mine.reset();
        const int64_t from = clock(CLOCK_MONOTONIC);
        wake.wait(l);
        idle += clock(CLOCK_MONOTONIC) - from;
        continue;
      }
      const auto next = pick(mine.get());
      const auto a = mine = *next;
      const unsigned k = a->next++, count = span(*a, k);
      a->next += count - 1;
      if (!k) a->drawn = good, a->idle = idle, idle = 0;
      if (a->next == a->tiles()) line.erase(next);
      const bool draw = a->drawn;
      ++busy, since = clock(CLOCK_MONOTONIC);
      l.unlock();
      if (!k) work.begun(*a);
      const int64_t began = clock(CLOCK_THREAD_CPUTIME_ID);
      if (draw) {
        const unsigned x = a->x + k % a->across() * wide, y = a->y + k / a->across() * high;
        work.tile(*a, x, std::min(x + count * wide, a->x + a->w), y, std::min(y + high, a->y + a->h));
      }
      l.lock();
      a->cpu += clock(CLOCK_THREAD_CPUTIME_ID) - began;
      since = 0;
      if (!--busy) wake.notify_all();
      a->left -= count;
      if (a->left) continue;
      ++packing;
      l.unlock();
      work.done(*a);
      l.lock();
      if (!--packing) wake.notify_all();
    }
  }
};
} // namespace crew
