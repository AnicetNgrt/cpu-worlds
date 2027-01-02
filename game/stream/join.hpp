// Joins the pieces of every picture and codes one H.264 stream per player. join.cpp makes a program of it that the gateway feeds,
// and a native program can use Player itself. All numbers are little endian.
#pragma once
#include "../worker/server/strip.hpp"
#include "../worker/server/depth-edges.hpp"
#include "still.hpp"
#include "video.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

namespace join {
using Bytes = std::vector<uint8_t>;
using Clock = std::chrono::steady_clock;
inline uint32_t us(Clock::time_point a, Clock::time_point b) { return uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(b - a).count()); }

struct Head { // in front of every message to the program
  uint32_t size; // of all that follows this number
  uint16_t kind;
  uint16_t quality; // begin: tenths of an x264 CRF step, or the quality of a JPEG
  uint32_t player, picture;
  uint16_t x, y, w, h; // piece: its place in the picture. begin: w and h of the picture
  uint16_t left, top;  // piece: where that place begins in what the worker drew. begin: left = JPEG, top = closest edge percent
};
static_assert(sizeof(Head) == 28);
enum Kind { Piece = 1, Leave, Key, Begin, Drop }; // Key: the next picture must stand alone. Drop: this picture will not be finished
constexpr size_t under_way = 32; // pictures per player
struct Coded { // in front of every coded picture
  uint32_t size, player, picture, key;
  uint32_t gather, code; // us from the first piece to the last, and from there to the end of coding
  uint32_t config, light; // bytes: decoder description (key pictures only), then optional edge choices and lights, then pictures
};
static_assert(sizeof(Coded) == 32);


// Takes the coded pictures: a Coded and what it describes. Called from the threads of the players, one picture at a time per player.
using Give = std::function<void(const Bytes &)>;

struct Picture {
  uint32_t number = 0;
  int width = 0, height = 0, quality = 0;
  bool still = false;
  unsigned percent = 0;
  std::vector<depth_edges::Edge> edges;
  size_t covered = 0; // pixels that are there
  std::set<uint32_t> taken; // places of the pieces that came. The first answer counts
  Bytes planes, light;
  Clock::time_point began, first, last;
  bool whole() const { return covered == size_t(width) * height; }
};

// One piece, from planes of w x h without gaps.
inline void paste(Picture &p, const Head &a, const uint8_t *from, unsigned w, unsigned h, unsigned left, unsigned top) {
  uint8_t *to = p.planes.data();
  for (int k = 0; k < 3; k++) {
    const unsigned d = k ? 2 : 1, wide = p.width / d;
    for (unsigned r = 0; r < a.h / d; r++) std::memcpy(to + size_t(a.y / d + r) * wide + a.x / d, from + size_t(top / d + r) * (w / d) + left / d, a.w / d);
    from += size_t(w / d) * (h / d);
    to += size_t(wide) * (p.height / d);
  }
}

class Player {
  const uint32_t id;
  const Give give;
  std::mutex gate;
  std::condition_variable wake;
  std::map<uint32_t, std::shared_ptr<Picture>> open; // under way, in the order they are shown
  std::deque<std::shared_ptr<Picture>> next; // whole, for the coder
  std::vector<Bytes> spare;
  bool key = true, ended = false;
  // Coded pictures leave as long after the moment of their camera as half of them need, so they are shown nearly as evenly as they were begun.
  // Later ones leave at once.
  struct Ready { Clock::time_point due; Bytes body; };
  std::deque<Ready> ready;
  std::deque<double> ages; // seconds the last pictures needed
  double age = 0; // seconds from the camera until one leaves
  std::condition_variable leave;
  std::thread coder, porter;

  void aged(const Picture &p) {
    ages.push_back(std::chrono::duration<double>(Clock::now() - p.began).count());
    if (ages.size() > 20) ages.pop_front();
    auto of = std::vector<double>(ages.begin(), ages.end());
    std::sort(of.begin(), of.end());
    const double middle = of[of.size() / 2];
    age = age ? age + .15 * (middle - age) : middle;
  }
  void coded(const Picture &p, Bytes body) {
    std::lock_guard l(gate);
    aged(p);
    // An early one is held 50 ms at most.
    ready.push_back({std::min(p.began + std::chrono::microseconds(int64_t(1e6 * age)), Clock::now() + std::chrono::milliseconds(50)), std::move(body)});
    leave.notify_one();
  }
  void carry() {
    std::unique_lock l(gate);
    for (;;) {
      leave.wait(l, [&] { return ended || !ready.empty(); });
      if (ended) return;
      const auto due = ready.front().due;
      if (Clock::now() < due) { leave.wait_until(l, due); continue; }
      const Bytes b = std::move(ready.front().body);
      ready.pop_front();
      l.unlock();
      give(b);
      l.lock();
    }
  }

  void code() {
    std::unique_ptr<Video> video;
    int quality = 0;
    for (;;) {
      std::shared_ptr<Picture> p;
      bool fresh;
      {
        std::unique_lock l(gate);
        wake.wait(l, [&] { return ended || !next.empty(); });
        if (ended) return;
        // The coder is behind: what waits is left out if the one after it is past its moment too.
        while (next.size() > 1 && std::chrono::duration<double>(Clock::now() - next[1]->began).count() > age) {
          spare.push_back(std::move(next.front()->planes));
          next.pop_front();
        }
        p = next.front();
        next.pop_front();
        fresh = key;
        key = false;
      }
      if (p->still) {
        Bytes out(sizeof(Coded));
        if (p->percent) depth_edges::select(out, p->edges, p->percent);
        const auto extras = uint32_t(out.size() - sizeof(Coded));
        still(p->planes.data(), unsigned(p->width), unsigned(p->height), p->quality, out);
        const Coded head{uint32_t(out.size() - 4), id, p->number, 1, us(p->first, p->last), us(p->last, Clock::now()), 0, extras};
        std::memcpy(out.data(), &head, sizeof head);
        coded(*p, std::move(out));
        std::lock_guard l(gate);
        spare.push_back(std::move(p->planes));
        continue;
      }
      if (!video || video->width != p->width || video->height != p->height) {
        video = std::make_unique<Video>(p->width, p->height, 8, float(p->quality) / 10);
        fresh = true;
      } else if (quality != p->quality) video->quality(float(p->quality) / 10);
      quality = p->quality;
      Bytes out(sizeof(Coded));
      if (fresh) out.insert(out.end(), video->avcc.begin(), video->avcc.end());
      const uint32_t config = uint32_t(out.size() - sizeof(Coded));
      if (p->percent) depth_edges::select(out, p->edges, p->percent);
      out.insert(out.end(), p->light.begin(), p->light.end());
      const auto extras = uint32_t(out.size() - sizeof(Coded) - config);
      const bool isKey = video->encode(p->planes.data(), fresh, out);
      const Coded head{uint32_t(out.size() - 4), id, p->number, isKey, us(p->first, p->last), us(p->last, Clock::now()), config, extras};
      std::memcpy(out.data(), &head, sizeof head);
      coded(*p, std::move(out));
      std::lock_guard l(gate);
      spare.push_back(std::move(p->planes));
    }
  }

public:
  Player(uint32_t id, Give to) : id(id), give(std::move(to)), coder([this] { code(); }), porter([this] { carry(); }) {}
  ~Player() {
    { std::lock_guard l(gate); ended = true; }
    wake.notify_one(), leave.notify_all();
    coder.join(), porter.join();
  }
  // Seconds after its camera a picture that is whole must go to the coder, to leave in time.
  double after() { std::lock_guard l(gate); return age - .02; }
  void askKey() { std::lock_guard l(gate); key = true; }

  void begin(const Head &h, Clock::time_point camera) {
    if (!h.w || !h.h || (h.w | h.h) & 1) return;
    auto p = std::make_shared<Picture>();
    p->number = h.picture;
    p->began = camera;
    p->width = h.w;
    p->height = h.h;
    p->quality = h.quality;
    p->still = h.left == 1;
    p->percent = h.top <= 100 ? h.top : 0;
    std::lock_guard l(gate);
    if (!spare.empty()) { p->planes = std::move(spare.back()); spare.pop_back(); }
    p->planes.resize(size_t(h.w) * h.h * 3 / 2);
    open[h.picture] = p;
    if (open.size() > under_way) open.erase(open.begin());
    pass();
  }
  void drop(uint32_t picture) {
    std::lock_guard l(gate);
    if (const auto at = open.find(picture); at != open.end()) aged(*at->second), open.erase(at);
    pass();
  }
  // False: this is no piece of that picture, and the picture is not shown.
  bool put(const Head &h, const Bytes &body) {
    unsigned w = h.w, rows = h.h;
    thread_local Bytes tight;
    size_t lights = body.empty() ? 0 : strip::read(body.data(), body.size(), w, rows, tight);
    std::shared_ptr<Picture> p;
    {
      std::lock_guard l(gate);
      const auto at = open.find(h.picture);
      if (at == open.end()) return true; // dropped meanwhile
      p = at->second;
      if (!lights || h.left + h.w > w || h.top + h.h > rows || !h.w || !h.h || h.x + h.w > p->width || h.y + h.h > p->height || (h.x | h.y | h.w | h.h | h.left | h.top) & 1) {
        fprintf(stderr, "Joiner: a broken piece, player %u, picture %u\n", h.player, h.picture);
        open.erase(at);
        pass();
        return false;
      }
      if (!p->taken.insert(uint32_t(h.y) << 16 | h.x).second) return true;
      if (p->percent && !depth_edges::read(body, lights, size_t(h.w) * h.h / 4, p->edges)) {
        open.erase(at);
        pass();
        return false;
      }
      if (p->taken.size() == 1) p->first = Clock::now();
    }
    paste(*p, h, tight.data(), w, rows, h.left, h.top);
    std::lock_guard l(gate);
    p->light.insert(p->light.end(), body.begin() + long(lights), body.end());
    p->covered += size_t(h.w) * h.h;
    if (!p->whole()) return true;
    p->last = Clock::now();
    pass();
    return true;
  }

private:
  // Pictures go to the coder in order: a whole one waits until those before it are whole or dropped.
  void pass() {
    while (!open.empty() && open.begin()->second->whole()) {
      next.push_back(open.begin()->second);
      open.erase(open.begin());
    }
    if (!next.empty()) wake.notify_one();
  }
};
} // namespace join
