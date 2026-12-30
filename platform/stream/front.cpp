// The front: web server, game loop and one video stream per player.
//   game loop       120 times a second: advance the game, ask the engine for nearest surfaces; 60 times a second: publish a camera
//                   to each player whose network keeps up
//   surface thread  brings the engine's answers back to the game
//   per player      socket thread reads input; `collect` copies finished pictures out of shared memory; `stream` encodes and sends them
// Every finished picture is encoded and sent, in order, at full quality. When a network is too slow, the front asks the engine
// for fewer pictures instead of dropping or squeezing them.
#include "../play/vec.h"
#include "http.h"
#include "shm.h"
#include "video.h"
#include <condition_variable>
#include <csignal>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <sys/socket.h>
#include <sys/un.h>
#include <utility>
#include <vector>

namespace {
namespace fs = std::filesystem;
constexpr uint64_t MS = 1000000;
constexpr uint64_t STEP = 1000000000 / 120; // of the game. Every second step may ask the engine for a picture
constexpr double SPARE = 3;                 // pictures that may be under way beyond what the network carries at its best
constexpr int ENCODER_THREADS = 4;

struct Picture {
  uint64_t number, camera, done, collected;
  float cpu;
  uint32_t vms;
  uint8_t pixels[CPUW_PIXEL_BYTES];
};

struct Header { // before each picture, 48 bytes. platform/web/page.js reads it
  uint32_t key, vms;
  double number, camera, input_at; // input_at: the page's own clock, in seconds, when it sent the newest input this picture shows
  float draw_ms, wait_ms, encode_ms, cpu_s;
};

struct Shown { // from the page, for each picture it shows. Its only other binary message is CpuwIntent
  uint32_t kind;    // 2
  uint32_t waiting; // decoded pictures that still wait for the screen
  double number;
};

fs::path here; // the folder this program is in
std::mutex game_lock;
std::optional<play::Game> game;
std::string version;
std::atomic<bool> moving{false};

std::string hex(const std::vector<uint8_t> &v) {
  static const char *digits = "0123456789abcdef";
  std::string s;
  for (uint8_t b : v) s += digits[b >> 4], s += digits[b & 15];
  return s;
}

// A connection to the engine that answers where the nearest surface is
class Surface {
  int fd = -1;

public:
  ~Surface() { drop(); }
  void drop() {
    if (fd >= 0) close(fd);
    fd = -1;
  }
  bool connect() {
    if (fd >= 0) return true;
    sockaddr_un at{};
    at.sun_family = AF_UNIX;
    strncpy(at.sun_path, (shm_folder() + "/surface").c_str(), sizeof at.sun_path - 1);
    fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (::connect(fd, reinterpret_cast<sockaddr *>(&at), sizeof at) == 0) return true;
    drop();
    return false;
  }
  bool ask(std::span<const CpuwAsk> q, int flags) { return fd >= 0 && send(fd, q.data(), q.size_bytes(), MSG_NOSIGNAL | flags) > 0; }
  size_t answers(std::span<CpuwAnswer> a) { // 0 once the engine is gone
    ssize_t n = fd >= 0 ? recv(fd, a.data(), a.size_bytes(), 0) : 0;
    return n > 0 ? size_t(n) / sizeof(CpuwAnswer) : 0;
  }
};

std::mutex surface_lock;
Surface surface; // the game's own. The loop asks, the surface thread reads

void surfaces() {
  CpuwAnswer a[64];
  for (;;) {
    {
      std::lock_guard g(surface_lock);
      surface.drop();
    }
    for (;; usleep(100000)) {
      std::lock_guard g(surface_lock);
      if (surface.connect()) break;
    }
    while (size_t n = surface.answers(a)) {
      std::lock_guard g(game_lock);
      game->answers({a, n}, now_ns());
    }
  }
}

class Player {
  static constexpr size_t RING = 1024;
  const std::shared_ptr<Socket> socket;
  const std::string identity; // random, made by the page
  const std::string folder;
  Mapped<CpuwCamera> camera;
  Mapped<CpuwFrame> frame;
  std::atomic<bool> gone{false}, key{false};

  // Under game_lock
  uint32_t id = 0; // in the game
  CpuwCamera next{};
  std::deque<std::pair<uint64_t, double>> inputs; // when each input arrived, and the page's clock when it was sent
  double input_at = 0;
  uint32_t every = 1, beat = 0; // of 60 pictures per second

  std::mutex m; // everything below
  std::condition_variable more;
  std::deque<std::unique_ptr<Picture>> ready, spare;
  struct { uint64_t published; double input_at; } cameras[RING]{};
  uint64_t done[RING]{}; // when each picture was finished
  bool alone[RING]{};    // it was the only one under way, so its delay is the network's own
  uint64_t made = 0, missed = 0, shown = 0, best = 0;
  std::deque<uint64_t> shows; // when the page confirmed pictures, last second only
  uint32_t waited = 0, reports = 0;
  uint64_t waiting_since = 0;
  bool skip = false;

  bool framed() { // the engine made its frame
    std::error_code e;
    const auto size = fs::file_size(folder + "/frame", e);
    if (e || !size) return false;
    if (size != sizeof(CpuwFrame)) throw std::runtime_error(std::to_string(size) + " bytes, not " + std::to_string(sizeof(CpuwFrame)));
    if (!frame && !frame.open(folder + "/frame", false)) throw std::runtime_error("it cannot be opened");
    const uint32_t magic = atom(frame->magic).load(std::memory_order_acquire);
    if (!magic) return false;
    if (magic != CPUW_FRAME_MAGIC || frame->version != CPUW_FRAME_VERSION) {
      std::ostringstream s;
      s << std::hex << "magic " << magic << " version " << frame->version << ", not " << CPUW_FRAME_MAGIC << " version " << CPUW_FRAME_VERSION;
      throw std::runtime_error(s.str());
    }
    return true;
  }

  void collect() {
    try {
      while (!gone && !framed()) usleep(2000);
    } catch (const std::exception &e) {
      std::cerr << "The engine's frame has another layout than contracts/frame.h: " << e.what() << std::endl;
      return;
    }
    for (uint64_t last = 0; !gone;) {
      const uint32_t wake = atom(frame->wake).load();
      const uint64_t newest = atom(frame->newest).load(std::memory_order_acquire);
      if (newest < last) { // the engine started again and counts from the beginning
        last = newest;
        std::lock_guard g(m);
        made = shown = newest;
      }
      if (newest == last) {
        futex_wait(frame->wake, wake, 100 * MS);
        continue;
      }
      while (last < newest) {
        last++;
        std::unique_ptr<Picture> p;
        {
          std::lock_guard g(m);
          if (!spare.empty()) p = std::move(spare.back()), spare.pop_back();
        }
        if (!p) p.reset(new Picture);
        CpuwSlot &s = frame->slot[last % CPUW_SLOTS];
        bool whole = atom(s.number).load(std::memory_order_acquire) == last;
        if (whole) {
          p->number = last, p->camera = s.camera, p->done = s.done_ns, p->vms = s.vms, p->cpu = 0;
          for (float c : s.cpu_s) p->cpu += c;
          memcpy(p->pixels, s.pixels, sizeof p->pixels);
          std::atomic_thread_fence(std::memory_order_acquire);
          whole = atom(s.number).load(std::memory_order_relaxed) == last;
        }
        p->collected = now_ns();
        std::lock_guard g(m);
        done[last % RING] = p->done;
        alone[last % RING] = shown + 1 == last;
        made = last;
        if (whole) ready.push_back(std::move(p)), more.notify_one();
        else missed++, spare.push_back(std::move(p));
      }
    }
  }

  void stream() {
    Video video(CPUW_WIDTH, CPUW_HEIGHT, ENCODER_THREADS);
    if (!socket->text("{\"hello\":\"" + version + "\",\"codec\":\"" + video.codec() + "\",\"avcc\":\"" + hex(video.avcc()) + "\"}")) return;
    std::vector<uint8_t> bytes;
    uint64_t told = 0;
    for (int64_t index = 0;; index++) {
      std::unique_ptr<Picture> p;
      Header h{};
      {
        std::unique_lock l(m);
        more.wait(l, [&] { return gone || !ready.empty(); });
        if (gone) return;
        p = std::move(ready.front());
        ready.pop_front();
        const auto &c = cameras[p->camera % RING];
        h.input_at = c.input_at;
        h.draw_ms = float(double(p->done - c.published) / 1e6);
      }
      const uint64_t start = now_ns();
      bytes.clear();
      h.key = video.encode(p->pixels, index, key.exchange(false), bytes);
      h.vms = p->vms, h.number = double(p->number), h.camera = double(p->camera), h.cpu_s = p->cpu;
      h.wait_ms = float(double(start - p->done) / 1e6);
      h.encode_ms = float(double(now_ns() - start) / 1e6);
      if (!socket->send({reinterpret_cast<char *>(&h), sizeof h}, {reinterpret_cast<char *>(bytes.data()), bytes.size()}, false)) return;
      if (start - told > 250 * MS) {
        told = start;
        std::string s;
        {
          std::lock_guard g(game_lock);
          s = "{" + status();
        }
        {
          std::lock_guard g(m);
          s += ",\"made\":" + std::to_string(made) + ",\"missed\":" + std::to_string(missed) + "}";
        }
        if (!socket->text(s)) return;
      }
      std::lock_guard g(m);
      spare.push_back(std::move(p));
    }
  }

  void on_shown(uint64_t number, uint32_t waiting) {
    const uint64_t now = now_ns();
    std::lock_guard g(m);
    if (number > shown && number <= made && made - number < RING) {
      shown = number;
      const uint64_t took = now - done[number % RING];
      if (!best || took < best || alone[number % RING]) best = took;
      shows.push_back(now);
      while (now - shows.front() > 1000 * MS) shows.pop_front();
    }
    // The page shows one picture per screen refresh. One that usually waits there is pure delay: leave one out before it is drawn
    waited += waiting, reports++;
    if (now - waiting_since > 250 * MS) skip = waited * 2 > reports, waited = reports = 0, waiting_since = now;
  }

  // Under game_lock
  std::string status() {
    const play::Status t = game->status(id);
    std::ostringstream s;
    s << "\"planet\":" << t.planet << ",\"height\":" << t.height << ",\"distance\":" << t.distance << ",\"speed\":" << t.speed << ",\"zoom\":" << t.zoom
      << ",\"walking\":" << t.walking << ",\"players\":" << game->snapshot().size() << ",\"place\":\"" << place() << '"';
    return s.str();
  }
  std::string place() { // this player's line of Game::save, without the identity
    std::istringstream all(game->save());
    std::string name, rest, mine;
    while (all >> std::quoted(name) && std::getline(all, rest))
      if (name == identity) mine = rest;
    return mine;
  }
  void put(const std::string &place) {
    if (place.empty() || place.size() > 400 || place.find_first_not_of("0123456789.+-e ") != place.npos) return;
    std::ostringstream line;
    line << std::quoted(identity) << ' ' << place;
    if (id) game->leave(id);
    game->restore(line.str());
    id = game->join(identity, now_ns());
  }

  void command(const std::string &text) {
    std::istringstream s(text);
    std::string what, name;
    s >> what;
    if (what == "key") key = true;
    if (what == "flight" && s >> name && name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == name.npos) { // one of platform/play/flights
      const fs::path file = here / "play/flights" / (name + ".json");
      Surface own;
      if (!fs::exists(file) || !own.connect()) return;
      play::Flight f = play::load_flight(file, game->planets());
      f.settle(game->planets(), [&](std::span<const CpuwAsk> q, std::span<CpuwAnswer> a) {
        for (size_t at = 0; at < q.size(); at += 64) {
          const size_t n = std::min<size_t>(64, q.size() - at);
          if (!own.ask(q.subspan(at, n), 0) || own.answers(a.subspan(at, n)) != n) throw std::runtime_error("the engine left");
        }
      });
      std::lock_guard g(game_lock);
      game->fly(id, f, now_ns());
    }
    std::lock_guard g(game_lock);
    if (what == "heatmap") s >> next.heatmap;
    if (uint32_t rate; what == "rate" && s >> rate) every = 60 / std::clamp(rate, 1u, 60u);
    if (what == "vms") s >> next.min_vms >> next.max_vms;
    if (what == "place" && s >> name) game->go(id, name);
    if (what == "go") { // go PLANET HEIGHT: by day, looking down from space or along the ground
      uint32_t planet = 0;
      double height = 0;
      const auto &all = game->planets();
      if (!(s >> planet >> height) || planet >= all.size() || !(height > 0 && height < 1e12)) return;
      const play::Vec sun = all.sun(int(planet), game->time(now_ns())), up = play::unit(sun + play::east_of(sun) * -0.6), pos = up * (all[planet].radius + height);
      const play::Quat q = play::looking(up, 1, height > 1e6 ? -play::PI / 2 : -0.12);
      std::ostringstream line;
      line << std::setprecision(17) << planet;
      for (double v : {pos.x, pos.y, pos.z, q.x, q.y, q.z, q.w, 0.0}) line << ' ' << v;
      put(line.str() + " 0");
    }
  }

public:
  Player(std::shared_ptr<Socket> s, std::string who, std::string f) : socket(std::move(s)), identity(std::move(who)), folder(std::move(f)) {
    fs::create_directories(folder);
    if (!camera.open(folder + "/camera", true)) throw std::runtime_error("no shared memory in " + folder);
    next.world = 1, next.min_vms = 1, next.max_vms = 20;
  }
  ~Player() {
    std::error_code e;
    fs::remove_all(folder, e);
  }

  void join(const std::string &place) { // under game_lock
    id = game->join(identity, now_ns());
    put(place);
  }
  void leave() { game->leave(id); }

  void run() { // until the player leaves
    std::thread a([this] { collect(); }), b([this] {
      stream();
      socket->close();
    });
    std::string text;
    for (bool is_text; socket->receive(text, is_text);) {
      if (is_text) {
        try {
          command(text);
        } catch (const std::exception &e) {
          std::cerr << text << ": " << e.what() << std::endl;
        }
        continue;
      }
      if (text.size() == sizeof(Shown)) {
        Shown v;
        memcpy(&v, text.data(), sizeof v);
        on_shown(uint64_t(std::max(v.number, 0.0)), v.waiting);
      } else if (text.size() == sizeof(CpuwIntent)) {
        CpuwIntent v;
        memcpy(&v, text.data(), sizeof v);
        std::lock_guard g(game_lock);
        const uint64_t now = now_ns();
        inputs.emplace_back(now, v.at);
        game->input(id, v, now);
      }
    }
    {
      std::lock_guard g(m);
      gone = true;
    }
    socket->close();
    more.notify_all();
    a.join();
    b.join();
  }

  void tick() { // under game_lock
    if (++beat % every) return;
    const uint64_t now = now_ns();
    {
      std::lock_guard g(m);
      if (std::exchange(skip, false)) return;
      // What the network delivers in a second, times its shortest delay, is what fits on the way. More would only wait in a queue
      if (double(made - shown) > std::max<double>(double(shows.size()), 10) * double(best ? best : 500 * MS) / 1e9 + SPARE) return;
    }
    if (!game->camera(id, now, next)) return;
    next.number++;
    for (; !inputs.empty() && inputs.front().first <= next.input_ns; inputs.pop_front()) input_at = inputs.front().second;
    {
      std::lock_guard g(m);
      cameras[next.number % RING] = {now, input_at};
    }
    publish(*camera, next);
  }
  void tell_to_move() { socket->text("{\"move\":true}"); }
};

std::vector<Player *> players; // under game_lock

void welcome(const std::shared_ptr<Socket> &socket) {
  static std::atomic<uint32_t> count{0};
  std::string hello, place;
  bool text;
  if (!socket->receive(hello, text) || !text) return; // a line with the identity, a line with the place it was at, or nothing
  const size_t line = std::min(hello.find('\n'), hello.size());
  if (line < hello.size()) place = hello.substr(line + 1);
  Player p(socket, hello.substr(0, std::min<size_t>(line, 64)), shm_folder() + "/" + std::to_string(getpid()) + "-" + std::to_string(++count));
  {
    std::lock_guard g(game_lock);
    p.join(place);
    players.push_back(&p);
  }
  if (moving) p.tell_to_move();
  p.run();
  std::lock_guard g(game_lock);
  std::erase(players, &p);
  p.leave();
}

void loop() {
  CpuwAsk asks[256];
  uint64_t next = now_ns();
  for (uint64_t round = 0;; round++) {
    next += STEP;
    timespec t{time_t(next / 1000000000), long(next % 1000000000)};
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, nullptr);
    const uint64_t now = now_ns();
    if (now > next + 100 * MS) next = now;
    size_t n;
    {
      std::lock_guard g(game_lock);
      game->advance(now);
      n = game->asks(now, asks);
      if (round & 1)
        for (Player *p : players) p->tick();
    }
    std::lock_guard g(surface_lock);
    for (size_t at = 0; at < n; at += 64) surface.ask({asks + at, std::min<size_t>(64, n - at)}, MSG_DONTWAIT);
  }
}

std::string read_file(const fs::path &p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
} // namespace

int main() {
  sigset_t stop;
  sigemptyset(&stop);
  sigaddset(&stop, SIGTERM);
  sigaddset(&stop, SIGINT);
  pthread_sigmask(SIG_BLOCK, &stop, nullptr);

  here = fs::read_symlink("/proc/self/exe").parent_path();
  game.emplace(play::load_planets(here / "play/planets.json"), play::load_places(here / "play/places.json"), play::shared_time());
  std::map<std::string, Reply, std::less<>> files;
  const std::map<std::string, std::string> types = {{".html", "text/html; charset=utf-8"}, {".js", "text/javascript"}, {".json", "application/json"}, {".css", "text/css"}};
  size_t mark = std::hash<std::string>{}(read_file("/proc/self/exe"));
  for (auto &f : fs::directory_iterator(here / "web")) {
    Reply r;
    r.body = read_file(f.path());
    if (auto t = types.find(f.path().extension()); t != types.end()) r.type = t->second;
    mark = mark * 31 + std::hash<std::string>{}(r.body);
    files["/" + f.path().filename().string()] = r;
  }
  const char *named = getenv("CPUW_VERSION"), *port = getenv("CPUW_PORT");
  char name[17];
  snprintf(name, sizeof name, "%016zx", mark);
  version = named && *named ? named : name;
  files["/"] = files["/index.html"];
  files["/version"] = {200, "text/plain", version};
  std::error_code e;
  for (auto &d : fs::directory_iterator(shm_folder(), e))
    if (d.is_directory(e)) fs::remove_all(d.path(), e); // players of a front that crashed

  std::thread(loop).detach();
  std::thread(surfaces).detach();
  std::thread([&stop] {
    int signal;
    sigwait(&stop, &signal);
    moving = true;
    for (int i = 0; i < 150; i++) { // pages open the new connection first and only then leave this one
      {
        std::lock_guard g(game_lock);
        if (players.empty()) break;
        if (!i)
          for (Player *p : players) p->tell_to_move();
      }
      usleep(100000);
    }
    _exit(0);
  }).detach();

  Server server;
  const std::string own = "/" + version + "/"; // /VERSION/ANYTHING/file never changes
  server.get = [&](std::string_view path) {
    const bool keep = path.starts_with(own);
    auto f = files.find(keep ? path.substr(path.rfind('/')) : path);
    if (f == files.end()) return Reply{404, "text/plain", "not here"};
    Reply r = f->second;
    r.keep = keep;
    return r;
  };
  server.socket = welcome;
  server.serve(port ? atoi(port) : 8080);
}
