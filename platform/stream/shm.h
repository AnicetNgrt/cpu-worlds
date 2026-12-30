// Shared memory and waiting, as contracts/frame.h describes them. Used by the front and by the stand-in engine.
#pragma once
#include "../../contracts/frame.h"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <linux/futex.h>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>

constexpr uint32_t kCameraMagic = 'CPUW', kFrameMagic = 'CPUF';

template <class T> std::atomic_ref<T> atom(T &x) { return std::atomic_ref<T>(x); }

inline uint64_t now_ns() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return uint64_t(t.tv_sec) * 1000000000ull + uint64_t(t.tv_nsec);
}

inline std::string shm_folder() {
  const char *f = getenv("CPUW_SHM");
  return f && *f ? f : "/dev/shm/cpuw";
}

inline void futex_wait(uint32_t &word, uint32_t seen, uint64_t ns) {
  timespec t{time_t(ns / 1000000000), long(ns % 1000000000)};
  syscall(SYS_futex, &word, FUTEX_WAIT, seen, &t, nullptr, 0);
}
inline void futex_wake(uint32_t &word) { syscall(SYS_futex, &word, FUTEX_WAKE, 1 << 30, nullptr, nullptr, 0); }

// One mapped file. `make` creates it with zeros, otherwise it must already have its full size.
template <class T> class Mapped {
  T *p = nullptr;

public:
  Mapped() = default;
  Mapped(const Mapped &) = delete;
  Mapped &operator=(const Mapped &) = delete;
  ~Mapped() {
    if (p) munmap(p, sizeof(T));
  }
  bool open(const std::string &path, bool make) {
    int fd = ::open(path.c_str(), make ? O_RDWR | O_CREAT : O_RDWR, 0600);
    if (fd < 0) return false;
    struct stat s;
    bool ok = make ? ftruncate(fd, sizeof(T)) == 0 : fstat(fd, &s) == 0 && size_t(s.st_size) >= sizeof(T);
    void *m = ok ? mmap(nullptr, sizeof(T), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd, 0) : MAP_FAILED;
    close(fd);
    if (m == MAP_FAILED) return false;
    p = static_cast<T *>(m);
    return true;
  }
  T *operator->() const { return p; }
  T &operator*() const { return *p; }
  explicit operator bool() const { return p; }
};

constexpr size_t kCameraHead = offsetof(CpuwCamera, movers);

inline void publish(CpuwCamera &to, const CpuwCamera &from) {
  auto lock = atom(to.lock);
  uint32_t n = lock.load(std::memory_order_relaxed);
  lock.store(n + 1, std::memory_order_relaxed);
  std::atomic_thread_fence(std::memory_order_release);
  const size_t skip = offsetof(CpuwCamera, planet);
  memcpy(reinterpret_cast<char *>(&to) + skip, reinterpret_cast<const char *>(&from) + skip,
         kCameraHead - skip + from.mover_count * sizeof(CpuwMover));
  to.magic = kCameraMagic;
  to.version = 1;
  lock.store(n + 2, std::memory_order_release);
  futex_wake(to.lock);
}

// Copies the newest camera and returns the lock value it was read under.
inline uint32_t read_camera(CpuwCamera &from, CpuwCamera &to) {
  for (;;) {
    uint32_t a = atom(from.lock).load(std::memory_order_acquire);
    if (!(a & 1)) {
      memcpy(&to, &from, kCameraHead);
      if (to.mover_count > CPUW_MOVERS) to.mover_count = 0;
      memcpy(to.movers, from.movers, to.mover_count * sizeof(CpuwMover));
      std::atomic_thread_fence(std::memory_order_acquire);
      if (atom(from.lock).load(std::memory_order_relaxed) == a) return a;
    }
    std::this_thread::yield();
  }
}
