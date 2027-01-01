// c++ -std=c++17 -O2 -pthread game/test/crew.cpp -o /tmp/test-crew && /tmp/test-crew
// No camera may change under a running tile. Cancellation and the last
// short strip of each row must leave the accounting exact.
#ifdef NDEBUG
#error This test requires assertions
#endif
#include "../worker/server/crew.hpp"
#include "../worker/render/film-glow.hpp"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <unordered_map>

namespace {
struct Frame { unsigned number; };
using Crew = crew::Crew<Frame, peri_glow::Grid>;

void check(unsigned threads) {
  std::mutex gate;
  std::condition_variable changed;
  std::atomic<unsigned> frameNumber{0}, drawing{0};
  std::unordered_map<const Crew::Piece*, std::vector<uint8_t>> covered;
  unsigned completed = 0, begun = 0, stopped = 0, asked = 0;
  enum Pause { none, camera, tile } pause = camera;
  bool arrived = false;
  auto hold = [&](std::unique_lock<std::mutex> &lock, Pause where) {
    if (pause != where) return;
    arrived = true;
    changed.notify_all();
    changed.wait(lock, [&]{ return pause == none; });
  };
  auto await = [&](auto ready) {
    std::unique_lock lock(gate);
    assert(changed.wait_for(lock, std::chrono::seconds(15), ready));
  };
  auto resume = [&] {
    std::lock_guard lock(gate);
    pause = none;
    arrived = false;
    changed.notify_all();
  };
  Crew crew(threads, {
    [&](const Frame &f) {
      assert(!drawing);
      std::unique_lock lock(gate);
      frameNumber = f.number;
      hold(lock, camera);
      return true;
    },
    [&](Crew::Piece &p, unsigned x, unsigned end, unsigned y, unsigned bottom) {
      ++drawing;
      assert(frameNumber == p.of->number);
      assert(x >= p.x && x < end && end <= p.x+p.w && !(x%16) && !(end%16) && end-x <= 128);
      assert(y >= p.y && y < bottom && bottom <= p.y+p.h && !(y%2) && !(bottom%2) && bottom-y <= 8);
      assert(p.light.x0() == int(p.x) && p.light.x1() == int(p.x+p.w));
      assert(p.light.y0() == int(p.y) && p.light.y1() == int(p.y+p.h));
      std::unique_lock lock(gate);
      hold(lock, tile);
      auto &map = covered[&p];
      if (map.empty()) map.resize(p.w*p.h);
      for (unsigned j = y; j < bottom; ++j) for (unsigned i = x; i < end; ++i) {
        auto &cell = map[(j-p.y)*p.w+i-p.x];
        assert(!cell);
        cell = 1;
      }
      assert(frameNumber == p.of->number);
      --drawing;
    },
    [&](const Crew::Piece &) { std::lock_guard lock(gate); ++begun; },
    [&](Crew::Piece &p) {
      std::lock_guard lock(gate);
      assert(!p.left && p.next == p.tiles());
      if (p.drawn) {
        const auto &map = covered.at(&p);
        assert(std::all_of(map.begin(), map.end(), [](uint8_t v){ return v == 1; }));
      } else ++stopped;
      covered.erase(&p);
      ++completed;
      changed.notify_all();
    }
  });
  auto frame = [](unsigned n){ return std::make_shared<Frame>(Frame{n}); };
  crew.ask(frame(1), 16, 2, 128, 64);
  await([&]{ return arrived; });
  assert(crew.forget(1, 16, 2));
  resume();
  crew.clear();
  assert(!begun && !completed);
  pause = tile;
  crew.ask(frame(2), 0, 0, 1920, 1080);
  await([&]{ return arrived; });
  assert(!crew.forget(2, 0, 0));
  resume();
  await([&]{ return completed == 1; });
  crew.clear();
  assert(stopped == 1 && begun == 1 && covered.empty());
  asked = 1;
  auto f = frame(3);
  for (unsigned w : {32,48,64,80,96,112,128,144,160,176,192,240,256,272,512}) {
    for (unsigned h : {32,34,38,40,48,56,58,62,64,66,72,126,194}) {
      if (!(asked%17)) f = frame(f->number + 1);
      crew.ask(f, (asked%9)*16, (asked%11)*2, w, h);
      ++asked;
    }
  }
  crew.ask(frame(100), 0, 0, 1920, 1080);
  ++asked;
  await([&]{ return completed == asked; });
  crew.clear();
  assert(covered.empty() && completed == begun && stopped == 1);
  std::printf("%u threads, %u full pieces, both cancellations passed\n", threads, completed-1);
}
}
int main() {
  for (unsigned n : {1,2,5,16}) check(n);
}
