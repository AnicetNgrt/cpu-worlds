// Joins the strips of every picture and codes one H.264 stream per player. A child of the gateway (server/join.mjs):
// strips on stdin, coded pictures on stdout. All numbers are little endian.
#include "strip.hpp"
#include "video.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <unistd.h>

using Bytes = std::vector<uint8_t>;
using Clock = std::chrono::steady_clock;
static uint32_t us(Clock::time_point a, Clock::time_point b) { return uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(b - a).count()); }

struct Head { // in front of every message to the joiner
  uint32_t size; // of all that follows this number
  uint32_t kind; // 1 strip, 2 the player is gone, 3 the next picture must be a key picture
  uint32_t player, picture;
  uint16_t count; // strips of this picture
  uint16_t x, y, w, h;      // the strip's own place in the picture
  uint16_t left, top;       // where that begins in what the worker drew
  uint16_t width, height;   // the picture
  uint16_t quality;         // tenths of an x264 CRF step
};
static_assert(sizeof(Head) == 36);
struct Coded { // in front of every coded picture
  uint32_t size, player, picture, key;
  uint32_t gather, code; // us from the first strip to the last, and from there to the end of coding
  uint32_t config, light; // bytes: decoder description (key pictures only), then the lights, then the NAL units
};
static_assert(sizeof(Coded) == 32);

static bool take(void *to, size_t n) {
  for (auto *p = static_cast<uint8_t *>(to); n;) {
    const ssize_t got = read(0, p, n);
    if (got <= 0) return false;
    p += got;
    n -= size_t(got);
  }
  return true;
}
static void give(const Bytes &b) {
  static std::mutex one;
  std::lock_guard l(one);
  for (size_t at = 0; at < b.size();) {
    const ssize_t n = write(1, b.data() + at, b.size() - at);
    if (n <= 0) _exit(0); // the gateway is gone
    at += size_t(n);
  }
}

struct Picture {
  uint32_t number = 0;
  int width = 0, height = 0, quality = 0;
  unsigned count = 0, have = 0;
  Bytes planes, light;
  Clock::time_point first, last;
};

class Player {
  const uint32_t id;
  std::mutex gate;
  std::condition_variable wake;
  std::map<uint32_t, std::shared_ptr<Picture>> open; // pictures that still lack a strip
  std::deque<std::shared_ptr<Picture>> whole;
  std::vector<Bytes> spare;
  int64_t newest = -1;
  bool key = true, ended = false;
  std::thread coder;

  void code() {
    std::unique_ptr<Video> video;
    int quality = 0;
    for (;;) {
      std::shared_ptr<Picture> p;
      bool fresh;
      {
        std::unique_lock l(gate);
        wake.wait(l, [&] { return ended || !whole.empty(); });
        if (ended) return;
        p = whole.front();
        whole.pop_front();
        fresh = key;
        key = false;
      }
      if (!video || video->width != p->width || video->height != p->height) {
        video = std::make_unique<Video>(p->width, p->height, 4, float(p->quality) / 10);
        fresh = true;
      } else if (quality != p->quality) video->quality(float(p->quality) / 10);
      quality = p->quality;
      Bytes out(sizeof(Coded));
      if (fresh) out.insert(out.end(), video->avcc.begin(), video->avcc.end());
      const uint32_t config = uint32_t(out.size() - sizeof(Coded));
      out.insert(out.end(), p->light.begin(), p->light.end());
      const bool isKey = video->encode(p->planes.data(), fresh, out);
      const Coded head{uint32_t(out.size() - 4), id, p->number, isKey, us(p->first, p->last), us(p->last, Clock::now()), config, uint32_t(p->light.size())};
      std::memcpy(out.data(), &head, sizeof head);
      give(out);
      std::lock_guard l(gate);
      spare.push_back(std::move(p->planes));
    }
  }

public:
  explicit Player(uint32_t id) : id(id), coder([this] { code(); }) {}
  ~Player() {
    { std::lock_guard l(gate); ended = true; }
    wake.notify_one();
    coder.join();
  }
  void askKey() { std::lock_guard l(gate); key = true; }

  void put(const Head &h, const Bytes &body) {
    unsigned w, rows;
    thread_local Bytes tight;
    const size_t lights = strip::read(body.data(), body.size(), w, rows, tight);
    if (!lights || h.left + h.w > w || h.top + h.h > rows || h.x + h.w > h.width || h.y + h.h > h.height || (h.x | h.y | h.w | h.h | h.left | h.top | h.width | h.height) & 1) {
      fprintf(stderr, "Joiner: a strip that fits nowhere, player %u, picture %u\n", h.player, h.picture);
      return;
    }
    std::shared_ptr<Picture> p;
    {
      std::lock_guard l(gate);
      if (int64_t(h.picture) <= newest) return;
      auto &slot = open[h.picture];
      if (!slot) {
        slot = std::make_shared<Picture>();
        slot->number = h.picture;
        slot->width = h.width;
        slot->height = h.height;
        slot->quality = h.quality;
        slot->count = h.count;
        slot->first = Clock::now();
        if (!spare.empty()) { slot->planes = std::move(spare.back()); spare.pop_back(); }
        slot->planes.resize(size_t(h.width) * h.height * 3 / 2);
      }
      p = slot;
      if (p->width != h.width || p->height != h.height) return;
    }
    const uint8_t *from = tight.data();
    uint8_t *to = p->planes.data();
    for (int k = 0; k < 3; k++) {
      const unsigned d = k ? 2 : 1;
      for (unsigned r = 0; r < h.h / d; r++) std::memcpy(to + size_t(h.y / d + r) * (h.width / d) + h.x / d, from + size_t(h.top / d + r) * (w / d) + h.left / d, h.w / d);
      from += size_t(w / d) * (rows / d);
      to += size_t(h.width / d) * (h.height / d);
    }
    std::lock_guard l(gate);
    p->light.insert(p->light.end(), body.begin() + lights, body.end());
    if (++p->have < p->count || int64_t(p->number) <= newest) return;
    p->last = Clock::now();
    newest = p->number;
    open.erase(open.begin(), open.upper_bound(p->number)); // an older one can no longer be shown in order
    whole.push_back(p);
    wake.notify_one();
  }
};

int main() {
  std::map<uint32_t, std::shared_ptr<Player>> players;
  struct Job { std::shared_ptr<Player> player; Head head; Bytes body; };
  std::mutex gate;
  std::condition_variable wake;
  std::deque<Job> jobs;
  for (int k = 0; k < 4; k++) std::thread([&] {
    for (;;) {
      std::unique_lock l(gate);
      wake.wait(l, [&] { return !jobs.empty(); });
      Job j = std::move(jobs.front());
      jobs.pop_front();
      l.unlock();
      j.player->put(j.head, j.body);
    }
  }).detach();
  for (Head h; take(&h, sizeof h);) {
    if (h.size < sizeof h - 4 || h.size > 16u << 20) return 1;
    Bytes body(h.size - (sizeof h - 4));
    if (!take(body.data(), body.size())) break;
    if (h.kind == 2) { players.erase(h.player); continue; }
    auto &p = players[h.player];
    if (!p) p = std::make_shared<Player>(h.player);
    if (h.kind == 3) { p->askKey(); continue; }
    { std::lock_guard l(gate); jobs.push_back({p, h, std::move(body)}); }
    wake.notify_one();
  }
  _exit(0);
}
