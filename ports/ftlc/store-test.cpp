// The heap together with the store for large blocks, without the game. After a build, with B=$CPUW_BUILD/ftlc:
// ftlc -O2 -std=c++20 -include ports/ftlc/place.hpp ports/ftlc/store-test.cpp $B/heap/heap.o $B/controls-place-store.o -o store-test && ./store-test
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <thread>
#include <vector>
using ftl_place::At;
static std::atomic<int> wrong{0};
#define CHECK(x) do { if (!(x)) { ++wrong; std::printf("WRONG line %d: %s\n", __LINE__, #x); } } while (0)
static bool stored(const void* p) { return placeSize(p) != 0; }
static char sign(size_t i, int k) { return char(i * 31 + i / 4096 + k); }
static void fill(char* p, size_t n, int k) { for (size_t i = 0; i < n; i += 61) p[i] = sign(i, k); }
static bool right(const char* p, size_t n, int k) { for (size_t i = 0; i < n; i += 61) if (p[i] != sign(i, k)) return false; return true; }
static void other(void (*f)(void*), void* p) { std::thread([=] { f(p); }).join(); }

static void sizes() {
    for (int town : {3, ftl_place::scene}) {
        const At here(town);
        char *a = (char*)malloc(65535), *b = (char*)malloc(65536), *c = (char*)memalign(4096, 1 << 20), *d = (char*)memalign(8192, 1 << 20);
        CHECK(!stored(a) && stored(b) && stored(c) && !stored(d));
        CHECK(malloc_usable_size(b) >= 65536 && uintptr_t(c) % 4096 == 0 && uintptr_t(d) % 8192 == 0);
        const size_t slot = size_t(32) << 30;  // the addresses of one town
        CHECK(uintptr_t(b) / slot == uintptr_t(c) / slot);
        for (char* p : {a, b, c, d}) free(p);
        std::vector<float> v(20000), w(10000);
        CHECK(stored(v.data()) && !stored(w.data()));
        char *n = new char[65536], *m = new char[65535];
        CHECK(stored(n) && !stored(m));
        delete[] n; delete[] m;
    }
    const At nobody(ftl_place::none);
    void* p = malloc(1 << 20);
    CHECK(!stored(p));
    free(p);
}
static void notes() {
    CHECK(ftl_place::town == ftl_place::scene);
    { const At a(5); { const At b(7); CHECK(ftl_place::town == 7); } CHECK(ftl_place::town == 5);
      try { const At c(9); throw 1; } catch (int) {} CHECK(ftl_place::town == 5);
      std::thread([] { CHECK(ftl_place::town == ftl_place::scene); }).join(); }
    CHECK(ftl_place::town == ftl_place::scene);
}
static void grows() {
    const At here(4);
    char* z = (char*)calloc(1, 300000);
    for (int i = 0; i < 300000; ++i) if (z[i]) { CHECK(!"calloc gives zeros"); break; }
    fill(z, 300000, 1); free(z); z = (char*)calloc(3, 100000);
    for (int i = 0; i < 300000; ++i) if (z[i]) { CHECK(!"calloc gives zeros again"); break; }
    free(z);
    size_t n = 1000; char* p = (char*)malloc(n); fill(p, n, 2);
    for (size_t m : {size_t(60000), size_t(70000), size_t(3) << 20, size_t(40) << 20, size_t(90000), size_t(500), size_t(200000)}) {  // arena, store and back
        p = (char*)realloc(p, m);
        CHECK(stored(p) == (m >= 65536) && right(p, n < m ? n : m, 2));
        n = m; fill(p, n, 2);
    }
    { const At nobody(ftl_place::none); p = (char*)realloc(p, 400000); CHECK(!stored(p) && right(p, 200000, 2)); }
    p = (char*)realloc(p, 500000); CHECK(stored(p) && right(p, 200000, 2));
    free(p);
}
static void crossing() {
    char* p[6];
    for (int i = 0; i < 6; ++i) { const At here(10 + i); p[i] = (char*)malloc(100000 << i); fill(p[i], 100000 << i, i); }
    other([](void* q) { const At there(20); free(q); }, p[0]);
    other([](void* q) { const At there(ftl_place::none); free(q); }, p[1]);
    other([](void* q) { ::operator delete(q); }, p[2]);
    { const At there(21); free(p[3]); }
    p[4] = (char*)realloc(p[4], 5000000); CHECK(right(p[4], 1600000, 4)); free(p[4]);
    other([](void* q) { free(realloc(q, 70)); }, p[5]);
}
static void crowd() {  // many threads and towns; every block goes to another thread, which frees it
    std::atomic<char*> shelf[64]{};
    std::vector<std::thread> all;
    for (int t = 0; t < 12; ++t) all.emplace_back([&, t] {
        unsigned r = 77 * t + 1;
        for (int i = 0; i < 20000; ++i) {
            r = r * 1664525 + 1013904223;
            const At here((r >> 8) % 42);
            const size_t n = (r >> 12) % 3 ? 65536 + (r >> 10) % 300000 : (r >> 10) % 65536 + 16;
            char* p = (char*)malloc(n);
            std::memcpy(p, &n, 8); p[n - 1] = 9;
            if (char* q = shelf[(r >> 20) % 64].exchange(p)) { size_t m; std::memcpy(&m, q, 8); if (q[m - 1] != 9) ++wrong; free(q); }
        }
    });
    for (auto& t : all) t.join();
    for (auto& s : shelf) free(s.load());
}
static size_t own() { size_t kb = 0; char l[200]; std::FILE* f = std::fopen("/proc/self/status", "r"); while (std::fgets(l, sizeof l, f)) if (!std::strncmp(l, "RssAnon:", 8)) kb = std::atol(l + 8); std::fclose(f); return kb >> 10; }
static void pressure() {  // 400 MiB over a limit of 100: the store writes towns into files with memory of its own, and all comes back
    std::vector<char*> p;
    for (int i = 0; i < 100; ++i) { const At here(i % 5); placeSeen(i % 5); p.push_back((char*)malloc(4 << 20)); fill(p[i], 4 << 20, i); }
    const size_t before = own();
    for (int i = 0; i < 300 && own() > 250; ++i) usleep(100000);
    std::printf("own memory %zu MiB, after the store %zu\n", before, own());
    CHECK(before > 380 && own() <= 250);
    for (int i = 0; i < 100; i += 2) CHECK(right(p[i], 4 << 20, i));
    for (int i = 0; i < 100; ++i) other([](void* q) { free(q); }, p[i]);
}
int main() {
    setenv("PERI_PLACE_LIMIT", "100", 1); setenv("PERI_PLACE_IDLE", "1", 1); setenv("PERI_PLACE_ROOM", "8192", 1);
    notes(); sizes(); grows(); crossing(); crowd(); pressure(); sizes(); grows();
    std::printf(wrong ? "%d WRONG\n" : "all right\n", wrong.load());
    std::fflush(stdout); _exit(wrong != 0);
}
