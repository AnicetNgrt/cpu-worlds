// The front: web server, game loop and one video stream per player.
//   camera thread   60 times a second: step the game, publish a camera to each player whose network keeps up
//   per player      socket thread reads input; `collect` copies finished pictures out of shared memory; `stream` encodes and sends them
// Every finished picture is encoded and sent, in order, at full quality. When a network is too slow, the front asks the engine
// for fewer pictures instead of dropping or squeezing them.
#include "fly.h"
#include "http.h"
#include "shm.h"
#include "video.h"
#include <condition_variable>
#include <csignal>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace {
namespace fs = std::filesystem;
constexpr uint64_t MS = 1000000;
constexpr double RATE = 60;            // most pictures per second asked of the engine
constexpr uint64_t SLACK = 80 * MS;    // a network may lag this much behind its best before fewer pictures are asked for
constexpr int ENCODER_THREADS = 8;

struct Picture {
  uint64_t number, camera, done, collected;
  float cpu;
  uint32_t vms;
  uint8_t pixels[CPUW_PIXEL_BYTES];
};

struct Header { // before each picture, 48 bytes. platform/web/page.js reads it
  uint32_t key, vms;
  double number, camera, input_at; // input_at: the page's own clock when it sent the newest input this picture shows
  float draw_ms, wait_ms, encode_ms, cpu_s;
};

struct FromPage { // everything binary that a page sends
  uint32_t kind, extra; // 1 input, extra: buttons. 2 shown, extra: decoded pictures still waiting
  double value;         // 1: the page's clock in ms. 2: number of the picture shown
  float axes[7];        // input only: right up forward yaw pitch roll zoom
};

std::mutex game_lock;
Game game;
std::string version;
std::atomic<bool> moving{false};

std::string hex(const std::vector<uint8_t> &v) {
  static const char *digits = "0123456789abcdef";
  std::string s;
  for (uint8_t b : v) s += digits[b >> 4], s += digits[b & 15];
  return s;
}

class Player {
  static constexpr size_t RING = 1024;
  const uint32_t id;
  const std::shared_ptr<Socket> socket;
  const std::string folder;
  Mapped<CpuwCamera> camera;
  Mapped<CpuwFrame> frame;
  std::atomic<bool> gone{false}, key{false};

  // Under game_lock
  CpuwCamera next{};
  double input_at = 0;
  uint64_t input_ns = 0;

  std::mutex m; // everything below
  std::condition_variable more;
  std::deque<std::unique_ptr<Picture>> ready, spare;
  struct { uint64_t published; double input_at; } cameras[RING]{};
  uint64_t done[RING]{}; // when each picture was finished
  bool alone[RING]{};    // it was the only one under way, so its delay is the network's own
  uint64_t made = 0, missed = 0, shown = 0, best = 0;
  uint32_t least_waiting = 0;
  uint64_t waiting_since = 0;
  bool skip = false;

  void collect() {
    for (uint64_t last = 0; !gone;) {
      if (!frame && !(frame.open(folder + "/frame", false))) {
        usleep(2000);
        continue;
      }
      if (atom(frame->magic).load(std::memory_order_acquire) != kFrameMagic) {
        usleep(1000);
        continue;
      }
      const uint32_t wake = atom(frame->wake).load();
      const uint64_t newest = atom(frame->newest).load(std::memory_order_acquire);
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
          s = "{" + game.status(id) + ",\"players\":" + std::to_string(game.count()) + ",\"ticket\":\"" + game.ticket(id) + "\"";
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
    }
    // The page shows one picture per screen refresh. One that always waits there is pure delay: leave one out before it is drawn
    least_waiting = std::min(least_waiting, waiting);
    if (now - waiting_since > 500 * MS) skip = least_waiting > 0, least_waiting = ~0u, waiting_since = now;
  }

public:
  Player(uint32_t id, std::shared_ptr<Socket> s, std::string f) : id(id), socket(std::move(s)), folder(std::move(f)) {
    fs::create_directories(folder);
    if (!camera.open(folder + "/camera", true)) throw std::runtime_error("no shared memory in " + folder);
  }
  ~Player() {
    std::error_code e;
    fs::remove_all(folder, e);
  }

  void run() { // until the player leaves
    std::thread a([this] { collect(); }), b([this] {
      stream();
      socket->close();
    });
    std::string text;
    for (bool is_text; socket->receive(text, is_text);) {
      if (is_text) {
        if (text == "key") key = true;
        else {
          std::lock_guard g(game_lock);
          game.command(id, text);
        }
        continue;
      }
      FromPage f{};
      memcpy(&f, text.data(), std::min(text.size(), sizeof f));
      if (f.kind == 2) on_shown(uint64_t(std::max(f.value, 0.0)), f.extra);
      if (f.kind == 1 && text.size() >= 44) {
        for (float &x : f.axes)
          if (!std::isfinite(x)) x = 0;
        std::lock_guard g(game_lock);
        input_at = f.value, input_ns = now_ns();
        game.input(id, {f.axes[0], f.axes[1], f.axes[2], f.axes[3], f.axes[4], f.axes[5], f.axes[6], f.extra});
      }
    }
    {
      std::lock_guard g(m);
      gone = true;
    }
    more.notify_all();
    a.join();
    b.join();
  }

  void tick() { // under game_lock, 60 times a second
    const uint64_t now = now_ns();
    {
      std::lock_guard g(m);
      if (std::exchange(skip, false)) return;
      if (made > shown && now - done[(shown + 1) % RING] > (best ? best : 500 * MS) + SLACK) return;
      if (made > shown + RING / 2) return;
    }
    game.camera(id, next);
    next.input_ns = input_ns;
    {
      std::lock_guard g(m);
      cameras[next.number % RING] = {now, input_at};
    }
    publish(*camera, next);
  }
  void tell_to_move() { socket->text("{\"move\":true}"); }
};

std::vector<Player *> players; // under game_lock

void play(const std::shared_ptr<Socket> &socket) {
  static std::atomic<uint32_t> ids{0};
  std::string ticket;
  bool text;
  if (!socket->receive(ticket, text) || !text) return; // where the player was before, or nothing
  const uint32_t id = ++ids;
  Player p(id, socket, shm_folder() + "/" + std::to_string(getpid()) + "-" + std::to_string(id));
  {
    std::lock_guard g(game_lock);
    game.join(id, ticket);
    players.push_back(&p);
  }
  if (moving) p.tell_to_move();
  p.run();
  std::lock_guard g(game_lock);
  std::erase(players, &p);
  game.leave(id);
}

void loop() {
  uint64_t before = now_ns();
  const uint64_t step = uint64_t(1e9 / RATE);
  for (uint64_t next = before;;) {
    next += step;
    timespec t{time_t(next / 1000000000), long(next % 1000000000)};
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, nullptr);
    const uint64_t now = now_ns();
    if (now > next + 100 * MS) next = now;
    std::lock_guard g(game_lock);
    game.step(double(now - before) / 1e9);
    before = now;
    for (Player *p : players) p->tick();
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

  const fs::path here = fs::read_symlink("/proc/self/exe").parent_path();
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
  const std::string own = "/" + version + "/"; // files under the version's name never change
  server.get = [&](std::string_view path) {
    const bool keep = path.starts_with(own);
    auto f = files.find(keep ? path.substr(own.size() - 1) : path);
    if (f == files.end()) return Reply{404, "text/plain", "not here"};
    Reply r = f->second;
    r.keep = keep;
    return r;
  };
  server.socket = play;
  server.serve(port ? atoi(port) : 8080);
}
