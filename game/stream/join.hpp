// Joins the pieces of every picture and codes one H.264 stream per player. join.cpp makes a program of it that the gateway feeds,
// and a native program can use Player itself. All numbers are little endian.
#pragma once
#include "../worker/server/strip.hpp"
#include "still.hpp"
#include "video.hpp"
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
  uint16_t left, top;  // piece: where that place begins in what the worker drew. begin: left 1 = every picture a JPEG that stands alone, without its lights
};
static_assert(sizeof(Head) == 28);
enum Kind { Piece = 1, Leave, Key, Begin, Drop }; // Key: the next picture must stand alone. Drop: this picture will not be finished
constexpr size_t under_way = 3; // pictures per player
struct Coded { // in front of every coded picture
  uint32_t size, player, picture, key;
  uint32_t gather, code; // us from the first piece to the last, and from there to the end of coding
  uint32_t config, light; // bytes: decoder description (key pictures only), then the lights, then the NAL units
};
static_assert(sizeof(Coded) == 32);


// Takes the coded pictures: a Coded and what it describes. Called from the threads of the players, one picture at a time per player.
using Give = std::function<void(const Bytes &)>;

struct Picture {
  uint32_t number = 0;
  int width = 0, height = 0, quality = 0;
  bool still = false;
  size_t covered = 0; // pixels that are there
  std::set<uint32_t> taken; // places of the pieces that came. The first answer counts
  std::vector<Head> held; // pieces that came empty: they keep what the player saw last
  Bytes planes, light;
  Clock::time_point first, last;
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
  std::thread coder;

  void code() {
    std::unique_ptr<Video> video;
    std::shared_ptr<Picture> before;
    int quality = 0;
    for (;;) {
      std::shared_ptr<Picture> p;
      bool fresh;
      {
        std::unique_lock l(gate);
        wake.wait(l, [&] { return ended || !next.empty(); });
        if (ended) return;
        p = next.front();
        next.pop_front();
        fresh = key;
        key = false;
      }
      if (p->still) {
        Bytes out(sizeof(Coded));
        still(p->planes.data(), unsigned(p->width), unsigned(p->height), p->quality, out);
        const Coded head{uint32_t(out.size() - 4), id, p->number, 1, us(p->first, p->last), us(p->last, Clock::now()), 0, 0};
        std::memcpy(out.data(), &head, sizeof head);
        give(out);
        std::lock_guard l(gate);
        spare.push_back(std::move(p->planes));
        continue;
      }
      if (!video || video->width != p->width || video->height != p->height) {
        video = std::make_unique<Video>(p->width, p->height, 8, float(p->quality) / 10);
        fresh = true;
      } else if (quality != p->quality) video->quality(float(p->quality) / 10);
      quality = p->quality;
      for (const Head &h : p->held)
        if (before && before->width == p->width && before->height == p->height) paste(*p, h, before->planes.data(), p->width, p->height, h.x, h.y);
      Bytes out(sizeof(Coded));
      if (fresh) out.insert(out.end(), video->avcc.begin(), video->avcc.end());
      const uint32_t config = uint32_t(out.size() - sizeof(Coded));
      out.insert(out.end(), p->light.begin(), p->light.end());
      const bool isKey = video->encode(p->planes.data(), fresh, out);
      const Coded head{uint32_t(out.size() - 4), id, p->number, isKey, us(p->first, p->last), us(p->last, Clock::now()), config, uint32_t(p->light.size())};
      std::memcpy(out.data(), &head, sizeof head);
      give(out);
      std::swap(before, p);
      if (!p) continue;
      std::lock_guard l(gate);
      spare.push_back(std::move(p->planes));
    }
  }

public:
  Player(uint32_t id, Give to) : id(id), give(std::move(to)), coder([this] { code(); }) {}
  ~Player() {
    { std::lock_guard l(gate); ended = true; }
    wake.notify_one();
    coder.join();
  }
  void askKey() { std::lock_guard l(gate); key = true; }

  void begin(const Head &h) {
    if (!h.w || !h.h || (h.w | h.h) & 1) return;
    auto p = std::make_shared<Picture>();
    p->number = h.picture;
    p->width = h.w;
    p->height = h.h;
    p->quality = h.quality;
    p->still = h.left == 1;
    std::lock_guard l(gate);
    if (!spare.empty()) { p->planes = std::move(spare.back()); spare.pop_back(); }
    p->planes.resize(size_t(h.w) * h.h * 3 / 2);
    open[h.picture] = p;
    if (open.size() > under_way) open.erase(open.begin());
    pass();
  }
  void drop(uint32_t picture) {
    std::lock_guard l(gate);
    open.erase(picture);
    pass();
  }
  void put(const Head &h, const Bytes &body) {
    unsigned w = h.w, rows = h.h;
    thread_local Bytes tight;
    const size_t lights = body.empty() ? 0 : strip::read(body.data(), body.size(), w, rows, tight);
    std::shared_ptr<Picture> p;
    {
      std::lock_guard l(gate);
      const auto at = open.find(h.picture);
      if (at == open.end()) return;
      p = at->second;
      if ((!lights && !body.empty()) || (lights && (h.left + h.w > w || h.top + h.h > rows)) || !h.w || !h.h || h.x + h.w > p->width || h.y + h.h > p->height || (h.x | h.y | h.w | h.h | h.left | h.top) & 1) {
        fprintf(stderr, "Joiner: a broken piece, player %u, picture %u\n", h.player, h.picture);
        open.erase(at);
        return pass();
      }
      if (!p->taken.insert(uint32_t(h.y) << 16 | h.x).second) return;
      if (p->taken.size() == 1) p->first = Clock::now();
    }
    if (lights) paste(*p, h, tight.data(), w, rows, h.left, h.top);
    std::lock_guard l(gate);
    if (lights) p->light.insert(p->light.end(), body.begin() + lights, body.end());
    else p->held.push_back(h);
    p->covered += size_t(h.w) * h.h;
    if (!p->whole()) return;
    p->last = Clock::now();
    pass();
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
