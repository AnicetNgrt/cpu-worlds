#include "http.h"
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdexcept>
#include <strings.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <thread>
#include <unistd.h>

namespace {

// WebSocket needs SHA-1 once, for the greeting.
std::string sha1(std::string s) {
  uint32_t h[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
  const uint64_t bits = s.size() * 8;
  s += char(0x80);
  while (s.size() % 64 != 56) s += char(0);
  for (int i = 7; i >= 0; i--) s += char(bits >> (8 * i));
  auto rol = [](uint32_t x, int n) { return x << n | x >> (32 - n); };
  for (size_t at = 0; at < s.size(); at += 64) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++) {
      memcpy(&w[i], &s[at + size_t(i) * 4], 4);
      w[i] = ntohl(w[i]);
    }
    for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
      uint32_t f, k;
      if (i < 20) f = (b & c) | (~b & d), k = 0x5a827999;
      else if (i < 40) f = b ^ c ^ d, k = 0x6ed9eba1;
      else if (i < 60) f = (b & c) | (b & d) | (c & d), k = 0x8f1bbcdc;
      else f = b ^ c ^ d, k = 0xca62c1d6;
      uint32_t t = rol(a, 5) + f + e + k + w[i];
      e = d, d = c, c = rol(b, 30), b = a, a = t;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
  }
  std::string out;
  for (uint32_t x : h)
    for (int i = 3; i >= 0; i--) out += char(x >> (8 * i));
  return out;
}

std::string base64(std::string_view in) {
  static const char *abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  for (size_t i = 0; i < in.size(); i += 3) {
    uint32_t v = 0;
    for (size_t j = 0; j < 3; j++) v = v << 8 | (i + j < in.size() ? uint8_t(in[i + j]) : 0);
    for (size_t j = 0; j < 4; j++) out += j <= in.size() - i ? abc[v >> (18 - 6 * j) & 63] : '=';
  }
  return out;
}

bool write_all(int fd, iovec *v, int n) {
  while (n) {
    msghdr m{};
    m.msg_iov = v;
    m.msg_iovlen = size_t(n);
    ssize_t k = sendmsg(fd, &m, MSG_NOSIGNAL);
    if (k <= 0) {
      if (k < 0 && errno == EINTR) continue;
      return false;
    }
    while (n && size_t(k) >= v->iov_len) k -= ssize_t(v->iov_len), v++, n--;
    if (n) v->iov_base = static_cast<char *>(v->iov_base) + k, v->iov_len -= size_t(k);
  }
  return true;
}

std::string header(std::string_view request, const char *name) {
  size_t len = strlen(name);
  for (size_t at = request.find("\r\n"); at != request.npos; at = request.find("\r\n", at + 2)) {
    const char *line = request.data() + at + 2;
    if (request.size() - at - 2 <= len || strncasecmp(line, name, len) || line[len] != ':') continue;
    size_t from = request.find_first_not_of(' ', at + 2 + len + 1);
    return std::string(request.substr(from, request.find("\r\n", from) - from));
  }
  return {};
}

void answer(int fd, const Reply &r) {
  std::string head = "HTTP/1.1 " + std::to_string(r.status) + (r.status == 200 ? " OK" : " Not Found") + "\r\nContent-Type: " + r.type +
                     "\r\nContent-Length: " + std::to_string(r.body.size()) +
                     "\r\nConnection: close\r\nCache-Control: " + (r.keep ? "max-age=31536000, immutable" : "no-store") + "\r\n\r\n";
  iovec v[2] = {{head.data(), head.size()}, {const_cast<char *>(r.body.data()), r.body.size()}};
  write_all(fd, v, 2);
}

// One request per connection. A connection that stays open would keep a page at the old release after a switch.
void connection(const Server &server, int fd) {
  std::string in;
  char buffer[4096];
  size_t end;
  while ((end = in.find("\r\n\r\n")) == in.npos) {
    ssize_t n = in.size() < 65536 ? recv(fd, buffer, sizeof buffer, 0) : 0;
    if (n <= 0) {
      close(fd);
      return;
    }
    in.append(buffer, size_t(n));
  }
  std::string_view request(in.data(), end + 2);
  const size_t a = request.find(' '), b = request.find(' ', a + 1);
  if (request.substr(0, a) == "GET" && b != request.npos) {
    std::string_view target = request.substr(a + 1, b - a - 1);
    std::string key = header(request, "Sec-WebSocket-Key");
    if (!key.empty()) {
      std::string yes = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
                        base64(sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11")) + "\r\n\r\n";
      iovec v{yes.data(), yes.size()};
      auto s = std::make_shared<Socket>(fd);
      if (write_all(fd, &v, 1)) server.socket(s);
      return;
    }
    answer(fd, server.get(target.substr(0, target.find('?'))));
  }
  close(fd);
}

} // namespace

Socket::~Socket() { ::close(fd); }
void Socket::close() { shutdown(fd, SHUT_RDWR); }

bool Socket::read(void *to, size_t n) {
  char *p = static_cast<char *>(to);
  while (n) {
    ssize_t k = recv(fd, p, n, 0);
    if (k <= 0) return false;
    p += k, n -= size_t(k);
  }
  return true;
}

bool Socket::frame(int opcode, std::string_view head, std::string_view body) {
  const uint64_t n = head.size() + body.size();
  uint8_t h[10] = {uint8_t(0x80 | opcode)};
  size_t len = 2;
  if (n < 126) h[1] = uint8_t(n);
  else if (n < 65536) h[1] = 126, h[2] = uint8_t(n >> 8), h[3] = uint8_t(n), len = 4;
  else {
    h[1] = 127, len = 10;
    for (int i = 0; i < 8; i++) h[2 + i] = uint8_t(n >> (56 - 8 * i));
  }
  iovec v[3] = {{h, len}, {const_cast<char *>(head.data()), head.size()}, {const_cast<char *>(body.data()), body.size()}};
  std::lock_guard g(sending);
  return write_all(fd, v, 3);
}

bool Socket::send(std::string_view head, std::string_view body, bool text) { return frame(text ? 1 : 2, head, body); }

bool Socket::receive(std::string &message, bool &text) {
  message.clear();
  for (;;) {
    uint8_t h[2], mask[4];
    if (!read(h, 2)) return false;
    uint64_t n = h[1] & 127;
    if (n == 126) {
      uint8_t e[2];
      if (!read(e, 2)) return false;
      n = uint64_t(e[0]) << 8 | e[1];
    }
    if (n > 65535 || !(h[1] & 128) || !read(mask, 4)) return false; // nothing a page sends is that large
    std::string part(n, 0);
    if (!read(part.data(), n)) return false;
    for (size_t i = 0; i < n; i++) part[i] = char(part[i] ^ char(mask[i & 3]));
    const int op = h[0] & 15;
    if (op == 8) return false;
    if (op == 9) {
      if (!frame(10, part, {})) return false;
      continue;
    }
    if (op == 10) continue;
    if (op) text = op == 1;
    message += part;
    if (message.size() > 65535) return false;
    if (h[0] & 128) return true;
  }
}

void Server::serve(int port) {
  int s = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), yes = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
  sockaddr_in at{};
  at.sin_family = AF_INET;
  at.sin_port = htons(uint16_t(port));
  at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(s, reinterpret_cast<sockaddr *>(&at), sizeof at) || listen(s, 64)) throw std::runtime_error("port " + std::to_string(port) + " is taken");
  for (;;) {
    int fd = accept4(s, nullptr, nullptr, SOCK_CLOEXEC);
    if (fd < 0) continue;
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    timeval quiet{60, 0}; // a page says something at least every 20 seconds
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &quiet, sizeof quiet);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &quiet, sizeof quiet);
    std::thread([this, fd] { connection(*this, fd); }).detach();
  }
}
