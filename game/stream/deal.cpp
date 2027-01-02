// The dealer as a child of the gateway (server/deal.mjs). The gateway only says what every player should see now. The drawing VMs connect
// here for their pieces, and the coded pictures go back to the gateway.
// deal ADDRESS PORT [WIDE HIGH AHEAD MORE BUSY]
#include "deal.hpp"
#include <csignal>

using deal::Bytes;
struct Say { // from the gateway, all little endian
  uint32_t size;              // of all that follows this number
  uint32_t kind, player;
  uint32_t frame;             // see: the gateway's number of this view
  uint16_t w, h, quality;
  uint16_t most;              // see: never more VMs than so many for this player
  uint16_t options, elsewhere;  // see: elsewhere 1 = he has not come there by flying, and it is a hurry too. options: bit 0 JPEG, bits 1..3 square side, 4..10 closest edge percent
};                            // see: then the state of the world and the camera
static_assert(sizeof(Say) == 28);
enum { see = 1, leave, key, resume, hurry }; // hurry: the player has pressed or let go a key and see has just told what he sees now. resume: a player who was stopped looks at something else now
struct Tell { // to the gateway, in front of a coded picture (join::Coded, its picture is the gateway's number) or alone
  uint32_t size, kind, player, frame;
  uint32_t took, cpu, count;  // begun: VMs start to draw this view. Views between it and the one begun before are never drawn. drawn: us from its start until all pieces were there, CPU-us of all VMs, then deal::Dealer::Area for each piece
};
enum { picture = 1, drawn, vms, begun, stopped }; // stopped: two VMs were lost with the same piece of what this player sees. Nobody draws for him until resume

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
  if (argc > 6) set.wide = unsigned(atoi(argv[3])), set.high = unsigned(atoi(argv[4])), set.ahead = atof(argv[5]), set.more = atof(argv[6]);
  if (argc > 7) set.busy = atof(argv[7]);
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
    struct Row { uint32_t number, cores, pieces; float cpu, idle, oldest; };
    for (;; sleep(1)) {
      std::vector<Row> rows;
      for (const auto &s : dealer.seen()) rows.push_back({s.number, s.cores, s.pieces, float(s.cpu), float(s.idle), float(s.oldest)});
      const auto c = dealer.count();
      Bytes body(rows.size() * sizeof(Row) + 8);
      if (!rows.empty()) std::memcpy(body.data(), rows.data(), rows.size() * sizeof(Row));
      const uint32_t more[] = {c.late, c.stuck}; // behind the rows
      std::memcpy(body.data() + rows.size() * sizeof(Row), more, sizeof more);
      tell(vms, c.wrong, c.pictures, body.data(), body.size(), c.twice, c.refused, uint32_t(rows.size()));
    }
  }).detach();

  std::map<uint32_t, std::shared_ptr<Wish>> players;
  for (Say s; take(&s, sizeof s);) {
    if (s.size < sizeof s - 4 || s.size > 1u << 20) return 1;
    Bytes body(s.size - (sizeof s - 4));
    if (!take(body.data(), body.size())) break;
    if (s.kind == leave) { dealer.leave(s.player); players.erase(s.player); }
    else if (s.kind == key) dealer.key(s.player);
    else if (s.kind == resume) dealer.resume(s.player);
    else if (s.kind == hurry) dealer.hurry(s.player, false);
    else if (s.kind == see) {
      auto &p = players[s.player];
      const bool fresh = !p;
      if (fresh) p = std::make_shared<Wish>();
      {
        std::lock_guard l(p->gate);
        p->frame = s.frame;
        p->view = {s.w, s.h, s.quality, bool(s.options & 1), deal::Clock::now(), std::move(body)};
        const unsigned side = s.options >> 1 & 7, percent = s.options >> 4;
        if (side >= 2 && side <= 4 && percent && percent <= 100 && !(s.w % side) && !(s.h % side))
          p->view.side = side, p->view.percent = percent;
      }
      if (fresh) dealer.enter(s.player,
        [w = p, id = s.player](deal::View &v, uint32_t number) {
          std::lock_guard l(w->gate);
          if (w->frame == w->begun) return false; // nothing new to show
          v = w->view, w->begun = w->frame, w->frames[number] = w->frame;
          while (w->frames.size() > 64) w->frames.erase(w->frames.begin());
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
        },
        [id = s.player] { tell(stopped, id, 0, nullptr, 0); });
      if (p->most != s.most) dealer.limit(s.player, p->most = s.most);
      if (!fresh && s.elsewhere) dealer.hurry(s.player, true);
      if (!fresh) dealer.stir(s.player);
    }
    else return 1;
  }
  _exit(0);
}
