// The heap of the player. FTLC's own rounds every block up, 7 to 25% of the memory of a town, and never gives back what a town needs
// only while it is made ready: its malloc_trim does nothing. glibc's, which the C++ player has, fits exactly and gives back. This is its
// ancestor, Doug Lea's malloc, with an arena for each thread as in glibc's. build.py fetches it.
#define ONLY_MSPACES 1
#define MSPACES 1
#define USE_LOCKS 1
#define USE_SPIN_LOCKS 1
#define LOCK_AT_FORK 0
#define HAVE_MORECORE 0
#define HAVE_MREMAP 0
#define MALLOC_ALIGNMENT ((size_t)16)
#define MALLOC_INSPECT_ALL 1
#define NO_MALLINFO 1
#define NO_MALLOC_STATS 1
#define DEFAULT_GRANULARITY ((size_t)1 << 26)
#define DEFAULT_MMAP_THRESHOLD MAX_SIZE_T
#define DEFAULT_TRIM_THRESHOLD MAX_SIZE_T
#define MMAP(s) ftl_segment(s)
#define DIRECT_MMAP(s) MFAIL
#define MUNMAP(a, s) ftl_leave(a, s)
#include "place.hpp"
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>
namespace {
constexpr size_t PIECE = size_t(1) << 26, LARGE = size_t(1) << 25, PAGE = 4096;
constexpr int ARENAS = 64;
unsigned char owner[size_t(1) << 21];  // which arena has these 64 MB of the address space, 0: none
__thread int asking;  // the arena that dlmalloc works in now
void* map(size_t n) { void* p = mmap(nullptr, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); return p == MAP_FAILED ? nullptr : p; }
void* ftl_segment(size_t n) {
    char* p = static_cast<char*>(map(n + PIECE));
    if (!p) return reinterpret_cast<void*>(-1);
    char* at = reinterpret_cast<char*>((reinterpret_cast<uintptr_t>(p) + PIECE - 1) & ~(PIECE - 1));
    if (at > p) munmap(p, at - p);
    if (const size_t rest = p + PIECE - at) munmap(at + n, rest);
    for (size_t i = 0; i < n; i += PIECE) owner[reinterpret_cast<uintptr_t>(at + i) >> 26] = static_cast<unsigned char>(asking);
    return at;
}
int ftl_leave(void* a, size_t n) {
    for (size_t i = 0; i < n; i += PIECE) owner[(reinterpret_cast<uintptr_t>(a) + i) >> 26] = 0;
    return munmap(a, n);
}
}
#include "malloc.c"
namespace {
mspace arena[ARENAS + 1];
__thread int mine;
int threads, making;
struct Large { void* base; size_t size; };  // in front of a block of its own

__attribute__((noinline)) int settle() {
    const int a = 1 + __atomic_fetch_add(&threads, 1, __ATOMIC_RELAXED) % ARENAS;
    while (__atomic_exchange_n(&making, 1, __ATOMIC_ACQUIRE)) sched_yield();
    if (!arena[a]) { asking = a; mspace m = create_mspace(0, 1); __atomic_store_n(&arena[a], m, __ATOMIC_RELEASE); }
    __atomic_store_n(&making, 0, __ATOMIC_RELEASE);
    return mine = a;
}
inline int own() { return asking = mine ? mine : settle(); }
inline int arena_of(const void* p) { return owner[reinterpret_cast<uintptr_t>(p) >> 26]; }
// FTLC's containers ask malloc and not new, so this is where most large blocks of a town and of the scene come to their store. They belong to no arena.
inline void* stored(size_t n, size_t align) { return ftl_place::asked(n, align) ? ftl_place::block(n, align) : nullptr; }
inline Large& large(void* p) { return static_cast<Large*>(p)[-1]; }
void* take_large(size_t n, size_t align) {
    const size_t all = (n + align + sizeof(Large) + PAGE - 1) & ~(PAGE - 1);
    char* p = all < n ? nullptr : static_cast<char*>(map(all));
    if (!p) { errno = ENOMEM; return nullptr; }
    void* at = reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(p) + sizeof(Large) + align - 1) & ~(align - 1));
    large(at) = {p, all};
    return at;
}
void give_back(void* from, void* to, size_t used, void* sum) {
    const uintptr_t a = (reinterpret_cast<uintptr_t>(from) + PAGE - 1) & ~(PAGE - 1), e = reinterpret_cast<uintptr_t>(to) & ~(PAGE - 1);
    if (!used && e > a && !madvise(reinterpret_cast<void*>(a), e - a, MADV_DONTNEED)) *static_cast<size_t*>(sum) += e - a;
}
}
extern "C" {
void* malloc(size_t n) {
    if (void* p = stored(n, 16)) return p;
    return n >= LARGE ? take_large(n, 16) : mspace_malloc(arena[own()], n);
}
void free(void* p) {
    if (!p) return;
    if (const int a = arena_of(p)) { asking = a; mspace_free(arena[a], p); } else if (!placeTook(p)) munmap(large(p).base, large(p).size);
}
void* calloc(size_t n, size_t m) {
    size_t all;
    if (__builtin_mul_overflow(n, m, &all)) { errno = ENOMEM; return nullptr; }
    if (void* p = stored(all, 16)) return p;  // zero, as from the system
    return all >= LARGE ? take_large(all, 16) : mspace_calloc(arena[own()], 1, all);
}
size_t malloc_usable_size(void* p) {
    if (!p) return 0;
    if (arena_of(p)) return mspace_usable_size(p);
    if (const size_t n = placeSize(p)) return n;
    return static_cast<char*>(large(p).base) + large(p).size - static_cast<char*>(p);
}
void* realloc(void* p, size_t n) {
    if (!p) return malloc(n);
    if (!n) { free(p); return nullptr; }
    const int a = arena_of(p);
    if (a && n < LARGE && !ftl_place::asked(n, 16)) { asking = a; return mspace_realloc(arena[a], p, n); }
    const size_t had = malloc_usable_size(p);
    if (!a && n <= had && n > had / 2) return p;
    void* q = malloc(n);
    if (q) { memcpy(q, p, had < n ? had : n); free(p); }
    return q;
}
void* memalign(size_t align, size_t n) {
    if (void* p = stored(n, align)) return p;
    return n + align >= LARGE ? take_large(n, align < 16 ? 16 : align) : mspace_memalign(arena[own()], align, n);
}
void* aligned_alloc(size_t align, size_t n) { return memalign(align, n); }
int posix_memalign(void** to, size_t align, size_t n) { void* p = memalign(align, n); if (!p) return ENOMEM; *to = p; return 0; }
int mallopt(int, int) { return 1; }
// What lies free in the arenas goes back to the system, page by page, also between blocks in use.
int malloc_trim(size_t) {
    size_t sum = 0;
    for (int a = 1; a <= ARENAS; ++a) if (mspace m = __atomic_load_n(&arena[a], __ATOMIC_ACQUIRE)) { asking = a; mspace_inspect_all(m, give_back, &sum); }
    return sum > 0;
}
}
