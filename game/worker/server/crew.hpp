// All threads of a drawing VM. ask() lays down pieces of pictures. Every free thread takes the next tile of the first piece that has one,
// so many threads share a piece, and none is idle while a piece waits.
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
constexpr unsigned wide = 64, high = 16; // a tile, what one thread takes at a time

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
    Light light;
    unsigned across() const { return (w + wide - 1) / wide; }
    unsigned tiles() const { return across() * ((h + high - 1) / high); }
  };
  struct Work {
    std::function<bool(const Picture &)> turn; // nobody draws: bring the world and the tables to this picture. False: it cannot be drawn any more
    std::function<void(Piece &, unsigned x0, unsigned x1, unsigned y0, unsigned y1)> tile; // places in the picture
    std::function<void(Piece &)> done; // on the thread that drew the last tile
  };

  Crew(unsigned threads, Work w) : work(std::move(w)) {
    for (unsigned k = 0; k < threads; k++) hands.emplace_back([this] { hand(); });
  }
  ~Crew() {
    { std::lock_guard l(gate); over = true; }
    wake.notify_all();
    for (auto &t : hands) t.join();
  }
  void ask(Shown p, unsigned x, unsigned y, unsigned w, unsigned h) {
    auto a = std::make_shared<Piece>();
    a->of = std::move(p), a->x = x, a->y = y, a->w = w, a->h = h, a->left = a->tiles();
    a->rgb.reset(new uint8_t[size_t(w) * h * 3]);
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
  std::vector<std::thread> hands;

  static int64_t clock(clockid_t c) { timespec t; clock_gettime(c, &t); return t.tv_sec * 1000000ll + t.tv_nsec / 1000; }

  void hand() {
    std::unique_lock l(gate);
    for (;;) {
      if (!over && !line.empty() && line.front()->of != at && !busy) {
        const Shown p = line.front()->of;
        busy = 1, at.reset(); // so nobody begins a tile meanwhile, also not of the picture before
        l.unlock();
        const bool ok = work.turn(*p);
        l.lock();
        busy = 0, at = p, good = ok;
        wake.notify_all();
      }
      if (over) return;
      if (line.empty() || line.front()->of != at) {
        const int64_t since = clock(CLOCK_MONOTONIC);
        wake.wait(l);
        idle += clock(CLOCK_MONOTONIC) - since;
        continue;
      }
      const auto a = line.front();
      const unsigned k = a->next++;
      if (!k) a->drawn = good, a->idle = idle, idle = 0;
      if (a->next == a->tiles()) line.pop_front();
      const bool draw = a->drawn;
      ++busy;
      l.unlock();
      const int64_t began = clock(CLOCK_THREAD_CPUTIME_ID);
      if (draw) {
        const unsigned x = a->x + k % a->across() * wide, y = a->y + k / a->across() * high;
        work.tile(*a, x, std::min(x + wide, a->x + a->w), y, std::min(y + high, a->y + a->h));
      }
      l.lock();
      a->cpu += clock(CLOCK_THREAD_CPUTIME_ID) - began;
      if (!--busy) wake.notify_all();
      if (--a->left) continue;
      ++packing;
      l.unlock();
      work.done(*a);
      l.lock();
      if (!--packing) wake.notify_all();
    }
  }
};
} // namespace crew
