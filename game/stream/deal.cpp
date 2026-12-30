// The dealer as a child of the gateway (server/deal.mjs). The gateway only says what every player should see now. The drawing VMs connect
// here for their pieces, and the coded pictures go back to the gateway.
// deal ADDRESS PORT [WIDE HIGH AHEAD UNDER_WAY]
#include "deal.hpp"
#include <csignal>

using deal::Bytes;
struct Say { // from the gateway, all little endian
  uint32_t size;              // of all that follows this number
  uint32_t kind, player;
  uint32_t frame;             // see: the gateway's number of this view
  uint16_t w, h, quality;
  uint16_t most;              // see: never more VMs than so many for this player
  uint16_t still, none;       // see: still 1 = a JPEG, quality is then that of the JPEG
};                            // see: then the state of the world and the camera
static_assert(sizeof(Say) == 28);
enum { see = 1, leave, key };
struct Tell { // to the gateway, in front of a coded picture (join::Coded, its picture is the gateway's number) or alone
  uint32_t size, kind, player, frame;
  uint32_t took, cpu, count;  // begun: VMs start to draw this view. Views between it and the one begun before are never drawn. drawn: us from its start until all pieces were there, CPU-us of all VMs, then deal::Dealer::Area for each piece
};
enum { picture = 1, drawn, vms, begun };

static bool take(void *to, size_t n) {
  for (auto *p = static_cast<uint8_t *>(to); n;) {
    const ssize_t got = read(0, p, n);
    if (got <= 0) return false;
    p += got, n -= size_t(got);
  }
  return true;
}
// The gateway may be busy for a moment. The dealer does not wait for it.
static struct { std::mutex gate; std::condition_variable wake; std::deque<Bytes> line; } out;
static void tell(uint32_t kind, uint32_t player, uint32_t frame, const void *body, size_t n, uint32_t took = 0, uint32_t cpu = 0, uint32_t count = 0) {
  Bytes b(sizeof(Tell) + n);
  const Tell t{uint32_t(b.size() - 4), kind, player, frame, took, cpu, count};
  std::memcpy(b.data(), &t, sizeof t);
  if (n) std::memcpy(b.data() + sizeof t, body, n);
  std::lock_guard l(out.gate);
  out.line.push_back(std::move(b));
  out.wake.notify_one();
}
static void speak() {
  for (;;) {
    std::unique_lock l(out.gate);
    out.wake.wait(l, [] { return !out.line.empty(); });
    const Bytes b = std::move(out.line.front());
    out.line.pop_front();
    l.unlock();
    for (size_t at = 0; at < b.size();) {
      const ssize_t k = write(1, b.data() + at, b.size() - at);
      if (k <= 0) _exit(0); // the gateway is gone
      at += size_t(k);
    }
  }
}

struct Wish { // what one player should see now
  std::mutex gate;
  deal::View view;
  uint32_t frame = 0, begun = 0;
  uint16_t most = 0;
  std::map<uint32_t, uint32_t> frames; // the dealer's number of a picture, the gateway's
};

int main(int argc, char **argv) {
  if (argc < 3) return 2;
  signal(SIGPIPE, SIG_IGN);
  deal::Settings set;
  if (argc > 6) set.wide = unsigned(atoi(argv[3])), set.high = unsigned(atoi(argv[4])), set.ahead = atof(argv[5]), set.under_way = size_t(atoi(argv[6]));
  static deal::Dealer dealer(set);

  const int door = socket(AF_INET, SOCK_STREAM, 0);
  const int one = 1;
  setsockopt(door, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  sockaddr_in at{};
  at.sin_family = AF_INET, at.sin_port = htons(uint16_t(atoi(argv[2])));
  if (inet_pton(AF_INET, argv[1], &at.sin_addr) != 1 || at.sin_addr.s_addr == INADDR_ANY) return 2; // never on every address
  if (bind(door, reinterpret_cast<sockaddr *>(&at), sizeof at) || listen(door, 128)) return perror("deal"), 1;
  std::thread(speak).detach();
  std::thread([door] {
    for (;;) {
      const int fd = accept(door, nullptr, nullptr);
      if (fd >= 0) std::thread([fd] { dealer.serve(fd); }).detach();
      else usleep(10000);
    }
  }).detach();
  std::thread([] { // what every VM did
    struct Row { uint32_t number, cores, pieces; float cpu, idle; };
    for (;; sleep(1)) {
      std::vector<Row> rows;
      for (const auto &s : dealer.seen()) rows.push_back({s.number, s.cores, s.pieces, float(s.cpu), float(s.idle)});
      const auto c = dealer.count();
      tell(vms, 0, c.pictures, rows.data(), rows.size() * sizeof(Row), c.twice, c.refused, uint32_t(rows.size()));
    }
  }).detach();

  std::map<uint32_t, std::shared_ptr<Wish>> players;
  for (Say s; take(&s, sizeof s);) {
    if (s.size < sizeof s - 4 || s.size > 1u << 20) return 1;
    Bytes body(s.size - (sizeof s - 4));
    if (!take(body.data(), body.size())) break;
    if (s.kind == leave) { dealer.leave(s.player); players.erase(s.player); }
    else if (s.kind == key) dealer.key(s.player);
    else if (s.kind == see) {
      auto &p = players[s.player];
      const bool fresh = !p;
      if (fresh) p = std::make_shared<Wish>();
      {
        std::lock_guard l(p->gate);
        p->frame = s.frame;
        p->view = {s.w, s.h, s.quality, s.still == 1, std::move(body)};
      }
      if (fresh) dealer.enter(s.player,
        [w = p, id = s.player](deal::View &v, uint32_t number) {
          std::lock_guard l(w->gate);
          if (w->frame == w->begun) return false; // nothing new to show
          v = w->view, w->begun = w->frame, w->frames[number] = w->frame;
          while (w->frames.size() > 16) w->frames.erase(w->frames.begin());
          tell(begun, id, w->frame, nullptr, 0);
          return true;
        },
        [w = p](const Bytes &b) {
          join::Coded c;
          std::memcpy(&c, b.data(), sizeof c);
          std::unique_lock l(w->gate);
          const uint32_t frame = w->frames[c.picture];
          l.unlock();
          tell(picture, c.player, frame, b.data(), b.size());
        },
        [w = p, id = s.player](uint32_t number, double took, double cpu, const std::vector<deal::Dealer::Area> &areas) {
          std::unique_lock l(w->gate);
          const uint32_t frame = w->frames[number];
          l.unlock();
          tell(drawn, id, frame, areas.data(), areas.size() * sizeof areas[0], uint32_t(took * 1e6), uint32_t(cpu * 1e6), uint32_t(areas.size()));
        });
      if (p->most != s.most) dealer.limit(s.player, p->most = s.most);
      if (!fresh) dealer.stir(s.player);
    }
    else return 1;
  }
  _exit(0);
}
