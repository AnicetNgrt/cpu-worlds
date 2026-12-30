// Measures the network the way the engine uses it: many VMs answer one VM at the same moment.
// netcheck answer ADDRESS                        on every VM
// netcheck ask BYTES PER_SECOND SECONDS HOST...  asks each host for BYTES / hosts, PER_SECOND times per second (0: back to back)
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
static double now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }
static int open_socket(const char* host, bool listening) {
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(7490); int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  if (inet_pton(AF_INET, host, &a.sin_addr) != 1) { fprintf(stderr, "bad address %s\n", host); exit(1); }
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  if (listening ? bind(s, (sockaddr*)&a, sizeof a) || listen(s, 64) : connect(s, (sockaddr*)&a, sizeof a)) { perror(host); exit(1); }
  return s;
}
int main(int argc, char** argv) {
  if (argc == 3 && !strcmp(argv[1], "answer")) {
    int s = open_socket(argv[2], true);
    for (;;) {
      int c = accept(s, nullptr, nullptr), one = 1; if (c < 0) continue; setsockopt(c, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
      std::thread([c] { std::vector<char> data(4 << 20, 'x'); uint32_t n;
        while (recv(c, &n, 4, MSG_WAITALL) == 4 && n <= data.size()) for (size_t o = 0; o < n;) { ssize_t k = send(c, data.data() + o, n - o, MSG_NOSIGNAL); if (k <= 0) { close(c); return; } o += size_t(k); }
        close(c); }).detach();
    }
  }
  if (argc < 6 || strcmp(argv[1], "ask")) { fprintf(stderr, "netcheck answer ADDRESS | netcheck ask BYTES PER_SECOND SECONDS HOST...\n"); return 1; }
  double rate = atof(argv[3]), seconds = atof(argv[4]); int n = argc - 5; uint32_t each = uint32_t(atof(argv[2]) / n); std::vector<pollfd> p; std::vector<double> times; std::vector<char> sink(1 << 20);
  for (int i = 0; i < n; i++) p.push_back({open_socket(argv[5 + i], false), POLLIN, 0});
  double begin = now(), next = begin; std::vector<uint32_t> left(n);
  while (now() - begin < seconds * 1000) {
    double t = now(); if (rate > 0) { if (t < next) { usleep(useconds_t((next - t) * 1000)); } t = next = std::max(next, now() - 1000 / rate); next += 1000 / rate; t = now(); }
    for (int i = 0; i < n; i++) { left[i] = each; if (send(p[i].fd, &each, 4, MSG_NOSIGNAL) != 4) return 1; }
    for (int open = n; open;) { poll(p.data(), p.size(), -1); for (int i = 0; i < n; i++) if (p[i].revents && left[i]) { ssize_t k = recv(p[i].fd, sink.data(), std::min<size_t>(sink.size(), left[i]), MSG_DONTWAIT); if (k == 0) return 1; if (k > 0 && !(left[i] -= uint32_t(k))) open--; } }
    times.push_back(now() - t);
  }
  double took = (now() - begin) / 1000; std::vector<double> s = times; std::sort(s.begin(), s.end()); auto at = [&](double q) { return s[std::min(s.size() - 1, size_t(q * s.size()))]; };
  printf("%3d VMs %8.0f bytes  %6.1f/s  %.2f Gbit/s  ms: half %.2f  90%% %.2f  99%% %.2f  worst %.2f\n", n, double(each) * n, times.size() / took, times.size() * double(each) * n * 8 / took / 1e9, at(0.5), at(0.9), at(0.99), s.back());
}
