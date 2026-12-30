// The joiner as a child of the gateway (server/join.mjs): pieces on stdin, coded pictures on stdout.
#include "join.hpp"
#include <unistd.h>
using namespace join;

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
    if (h.kind == Leave) { players.erase(h.player); continue; }
    auto &p = players[h.player];
    if (!p) p = std::make_shared<Player>(h.player, give);
    if (h.kind == Key) { p->askKey(); continue; }
    if (h.kind == Begin) { p->begin(h); continue; }
    if (h.kind == Drop) { p->drop(h.picture); continue; }
    if (h.kind != Piece) return 1;
    { std::lock_guard l(gate); jobs.push_back({p, h, std::move(body)}); }
    wake.notify_one();
  }
  _exit(0);
}
