// What the VMs say to each other, and how a tile is packed without loss. Everything that arrives is length-checked.
#pragma once
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstddef>
#include "../../contracts/frame.h"
#include "../shared/iris.hpp"
#include "../shared/method.hpp"
namespace cw {
inline constexpr uint32_t MAGIC = 0x57555043, WIRE_VERSION = 1, LONGEST = 64 << 10;  // longest message in bytes
enum Message : uint32_t { HELLO = 1, JOB, TILE, DONE, DROP, PING, PONG };
struct Head { uint32_t magic, type, size; };                                   // size: bytes after the head
struct Hello { uint64_t build; uint32_t version, cores, square, zero; };       // worker, once. square: Method::square()
struct Eye { double time, pos[3], rot[4], fov_y; uint32_t planet, world; float exposure, zero; };  // everything that changes the picture: from CpuwCamera, and the exposure from Iris
struct Box { uint16_t x0, y0, x1, y1; };
struct Job { uint64_t batch; Eye eye; uint32_t urgent, count; };               // then count Box
struct Done { uint64_t batch; float cpu_s[STAGES], draw_s; uint32_t count; };  // then count float: CPU-seconds of each tile
struct Drawn { uint64_t batch; uint32_t index, zero; float meter[4]; };        // then the packed tile. meter: Picture::meter of its quarters
struct Mark { uint64_t value; };                                               // DROP: a batch nobody needs any more. PING: a time
struct Pong { uint64_t value; float taken, zero; };                            // the time back, and the share of its CPU time the host gave to others

inline uint64_t now_ns() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return uint64_t(t.tv_sec) * 1000000000 + uint64_t(t.tv_nsec); }
inline double now_s() { return double(now_ns()) * 1e-9; }
inline Eye eye_of(const CpuwCamera& c) { Eye e{}; e.time = c.time; memcpy(e.pos, c.pos, sizeof e.pos); memcpy(e.rot, c.rot, sizeof e.rot); e.fov_y = c.fov_y; e.planet = c.planet; e.world = c.world; return e; }
inline bool sane(const Eye& e) {
  double q = 0; for (double r : e.rot) q += r * r;
  for (double p : e.pos) if (!(std::fabs(p) < 1e13)) return false;
  return e.planet < CPUW_PLANETS && e.fov_y > 1e-7 && e.fov_y < 3.1 && std::fabs(q - 1) < 0.01 && std::fabs(e.time) < 1e15 && e.exposure > 0 && e.exposure < 1e9f;
}
inline View view_of(const Eye& e) {
  View v; Camera& c = v.camera; double x = e.rot[0], y = e.rot[1], z = e.rot[2], w = e.rot[3], k = 2 / (x * x + y * y + z * z + w * w);
  c.at = {e.pos[0], e.pos[1], e.pos[2]}; c.fov_y = e.fov_y; c.time = e.time; c.planet = int(e.planet);
  c.right = {1 - k * (y * y + z * z), k * (x * y + z * w), k * (x * z - y * w)}; c.up = {k * (x * y - z * w), 1 - k * (x * x + z * z), k * (y * z + x * w)}; c.back = {k * (x * z + y * w), k * (y * z - x * w), 1 - k * (x * x + y * y)};
  double hour = std::fmod(e.time, 86400) / 3600, a = (hour - 12) * M_PI / 12, tilt = -0.42; v.hour = float(hour); v.sun = {std::cos(a) * std::cos(tilt), -std::sin(a) * std::cos(tilt), std::sin(tilt)};
  v.exposure = e.exposure; return v;
}

// One plane of a tile: each byte minus the average around the byte above it, then 16 bytes at a time in as few bits as their largest needs.
// Layout: first byte, one nibble per 16 bytes, bits. `wide` is a multiple of 16, at most 64.
struct Row { alignas(64) uint8_t b[96]; uint8_t* at() { return b + 16; } void edges(int wide) { b[15] = b[16]; b[16 + wide] = b[15 + wide]; } };
inline __m128i above(const uint8_t* p) { auto l = [](const uint8_t* q) { return _mm_loadu_si128(reinterpret_cast<const __m128i*>(q)); }; return _mm_avg_epu8(_mm_avg_epu8(l(p - 1), l(p + 1)), l(p)); }
inline uint8_t* pack_plane(const uint8_t* from, int stride, int wide, int high, uint8_t* out) {
  Row last; memset(last.b, from[0], sizeof last.b); *out++ = from[0]; uint8_t* widths = out; int blocks = wide / 16 * high, n = 0; memset(widths, 0, size_t(blocks + 1) / 2); out += (blocks + 1) / 2;
  for (int y = 0; y < high; y++, from += stride) {
    for (int x = 0; x < wide; x += 16, n++) {
      __m128i d = _mm_sub_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(from + x)), above(last.at() + x)), sign = _mm_cmpgt_epi8(_mm_setzero_si128(), d), z = _mm_xor_si128(_mm_add_epi8(d, d), sign);
      uint64_t a = uint64_t(_mm_extract_epi64(z, 0)), b = uint64_t(_mm_extract_epi64(z, 1)), any = a | b; any |= any >> 32; any |= any >> 16; any |= any >> 8;
      int bits = 32 - __builtin_clz(uint32_t(any & 255) << 1 | 1) - 1; uint64_t mask = 0x0101010101010101u * ((1u << bits) - 1);
      widths[n / 2] |= uint8_t(bits << (n & 1) * 4); a = _pext_u64(a, mask); b = _pext_u64(b, mask); memcpy(out, &a, 8); out += bits; memcpy(out, &b, 8); out += bits;
    }
    memcpy(last.at(), from, size_t(wide)); last.edges(wide);
  }
  return out;
}
inline const uint8_t* unpack_plane(const uint8_t* in, const uint8_t* end, uint8_t* to, int stride, int wide, int high) {  // null when the data is broken
  int blocks = wide / 16 * high, n = 0; if (end - in < 1 + (blocks + 1) / 2 + 8) return nullptr;
  Row last; memset(last.b, *in++, sizeof last.b); const uint8_t* widths = in; in += (blocks + 1) / 2;
  for (int y = 0; y < high; y++, to += stride) {
    for (int x = 0; x < wide; x += 16, n++) {
      int bits = widths[n / 2] >> (n & 1) * 4 & 15; if (bits > 8 || end - in < 2 * bits + 8) return nullptr;
      uint64_t a, b, mask = 0x0101010101010101u * ((1u << bits) - 1); memcpy(&a, in, 8); in += bits; memcpy(&b, in, 8); in += bits;
      __m128i z = _mm_set_epi64x(int64_t(_pdep_u64(b, mask)), int64_t(_pdep_u64(a, mask))), one = _mm_set1_epi8(1), half = _mm_and_si128(_mm_srli_epi16(z, 1), _mm_set1_epi8(127));
      _mm_storeu_si128(reinterpret_cast<__m128i*>(to + x), _mm_add_epi8(_mm_xor_si128(half, _mm_sub_epi8(_mm_setzero_si128(), _mm_and_si128(z, one))), above(last.at() + x)));
    }
    memcpy(last.at(), to, size_t(wide)); last.edges(wide);
  }
  return in;
}
// The light meters of a tile, one per 32 x 32 pixels, in reading order.
template <class Use> void each_meter(Rect t, Use use) { int k = 0; for (int y = t.y0 / 32; y * 32 < t.y1; y++) for (int x = t.x0 / 32; x * 32 < t.x1; x++) use(k++, size_t(y * (WIDTH / 32) + x)); }
inline constexpr size_t PACKED = 64 * 64 * 2;  // more than any packed tile needs
inline size_t pack_tile(const uint8_t* picture, Rect t, uint8_t* out) {
  const uint8_t *u = picture + WIDTH * HEIGHT, *v = u + WIDTH * HEIGHT / 4; int c = t.y0 / 2 * (WIDTH / 2) + t.x0 / 2, w = t.x1 - t.x0, h = t.y1 - t.y0; uint8_t* o = out;
  o = pack_plane(picture + t.y0 * WIDTH + t.x0, WIDTH, w, h, o); o = pack_plane(u + c, WIDTH / 2, w / 2, h / 2, o); o = pack_plane(v + c, WIDTH / 2, w / 2, h / 2, o); memset(o, 0, 8); return size_t(o + 8 - out);
}
inline bool unpack_tile(const uint8_t* in, size_t size, uint8_t* picture, Rect t) {
  uint8_t *u = picture + WIDTH * HEIGHT, *v = u + WIDTH * HEIGHT / 4; int c = t.y0 / 2 * (WIDTH / 2) + t.x0 / 2, w = t.x1 - t.x0, h = t.y1 - t.y0; const uint8_t* end = in + size;
  return (in = unpack_plane(in, end, picture + t.y0 * WIDTH + t.x0, WIDTH, w, h)) && (in = unpack_plane(in, end, u + c, WIDTH / 2, w / 2, h / 2)) && (in = unpack_plane(in, end, v + c, WIDTH / 2, w / 2, h / 2)) && in + 8 == end;
}

// A connection that never blocks. Not thread-safe; the worker guards it with a lock.
class Link {
 public:
  int fd = -1; std::vector<uint8_t> in = std::vector<uint8_t>(1 << 20), out; size_t have = 0; uint64_t received = 0;
  void open(int socket) {
    close(); fd = socket; have = 0; out.clear(); int one = 1, floor_us = 5000, patience_ms = 2000; fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK); setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    setsockopt(fd, IPPROTO_TCP, 45 /* TCP_RTO_MIN_US */, &floor_us, sizeof floor_us);  // a lost packet is sent again after 5 ms instead of 200; older kernels refuse and work without
    setsockopt(fd, IPPROTO_TCP, TCP_USER_TIMEOUT, &patience_ms, sizeof patience_ms);
  }
  void close() { if (fd >= 0) ::close(fd); fd = -1; }
  ~Link() { close(); }
  Link() = default; Link(const Link&) = delete;
  bool flush() {  // false: broken
    size_t o = 0; while (o < out.size()) { ssize_t k = ::send(fd, out.data() + o, out.size() - o, MSG_NOSIGNAL | MSG_DONTWAIT); if (k < 0) { if (errno == EINTR) continue; if (errno != EAGAIN) return false; break; } o += size_t(k); }
    out.erase(out.begin(), out.begin() + long(o)); return out.size() < (8 << 20);
  }
  bool say(uint32_t type, const void* a, size_t na, const void* b = nullptr, size_t nb = 0) {
    Head h{MAGIC, type, uint32_t(na + nb)}; auto add = [&](const void* p, size_t n) { auto q = static_cast<const uint8_t*>(p); out.insert(out.end(), q, q + n); }; add(&h, sizeof h); add(a, na); if (nb) add(b, nb); return flush();
  }
  // Reads what is there and gives every whole message to use(type, bytes, size), which returns false when the message makes no sense.
  template <class Use> bool hear(Use use) {
    for (;;) {
      ssize_t k = ::recv(fd, in.data() + have, in.size() - have, MSG_DONTWAIT); if (k == 0) return false; if (k < 0) return errno == EAGAIN || errno == EINTR;
      have += size_t(k); received += size_t(k); size_t o = 0;
      while (have - o >= sizeof(Head)) {
        Head h; memcpy(&h, in.data() + o, sizeof h); if (h.magic != MAGIC || h.size > LONGEST) return false; if (have - o - sizeof h < h.size) break;
        if (!use(h.type, in.data() + o + sizeof h, size_t(h.size))) return false; o += sizeof h + h.size;
      }
      memmove(in.data(), in.data() + o, have - o); have -= o;
    }
  }
};
template <class T> bool take(T& to, const uint8_t* from, size_t size) { if (size < sizeof(T)) return false; memcpy(&to, from, sizeof(T)); return true; }
inline sockaddr_in address(const std::string& host) {
  sockaddr_in a{}; const char* p = getenv("CPUW_PORT"); int port = p ? atoi(p) : 7400; a.sin_family = AF_INET; a.sin_port = htons(uint16_t(port));
  if (port < 1 || port > 65535 || inet_pton(AF_INET, host.c_str(), &a.sin_addr) != 1) throw std::runtime_error("bad address: " + host); return a;
}
inline std::string shared_folder() { const char* s = getenv("CPUW_SHM"); return s ? s : "/dev/shm/cpuw"; }
uint64_t build_number();                                // the same program on both sides, or they do not talk
struct World { Scene scene; Standin planet; std::unique_ptr<Method> method; void open(Pool& pool); };
int serve(const std::string& workers);
int work(const std::string& listen);
void answer_surface(const std::string& folder);         // forever, on its own thread
}  // namespace cw
