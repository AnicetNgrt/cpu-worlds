#pragma once
// The store for large blocks, game/places/controls/place-store.cpp. Blocks of 64 KB and more lie together by town, and when the program holds more
// than PERI_PLACE_LIMIT, those of a town that nobody has looked at go into a file. For it the C++ build gives the object of each town, and the
// scene's, its own new, mmap, munmap, fread and istream::read. FTLC has no objects. So each call to a town notes for its thread which one it is,
// and these and malloc in heap.cpp ask the note: FTLC's containers take memory from malloc, not from new. No town
// starts threads. A thread begins with the note of the scene, which starts nearly all, and main() of the player puts it away.
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <istream>
#include <sys/mman.h>
#include <sys/types.h>
#include <type_traits>
#include <unistd.h>
#include <utility>
// Where a unit asks for memory first inside an unnamed namespace, FTLC looks there for the player's own new, unless it is declared before.
void* operator new(std::size_t);
void* operator new[](std::size_t);
void operator delete(void*) noexcept;
void operator delete[](void*) noexcept;
extern "C" {
void placeSeen(int);
void* placeNew(int, size_t, size_t);
void* placeMap(int, void*, size_t, int, int, int, off_t);
int placeUnmap(int, void*, size_t);
int placeTook(void*) noexcept;
size_t placeSize(const void*) noexcept;
size_t placeRead(void*, size_t, size_t, std::FILE*);
void* placeStream(void*, char*, long);
}
namespace ftl_place {
constexpr int scene = 500, none = 512; // none: more than the store has
inline thread_local int town = scene;
struct At {
    const int before = town;
    explicit At(int t) { town = t; }
    ~At() { town = before; }
    At(const At&) = delete;
};
// The store itself asks new and mmap too, and that is for nobody.
inline void seen(int t) { const At store(none); placeSeen(t); }
inline bool asked(size_t n, size_t align) { return n >= 65536 && align <= 4096 && town != none; }
inline void* block(size_t n, size_t align) { const int t = town; const At store(none); return placeNew(t, n, align); }
struct Stream {
    std::istream& from;
    std::istream& read(char* to, std::streamsize n) const { placeStream(&from, to, n); return from; }
};
inline Stream stream(std::istream& from) { return {from}; }
// What a thread runs, under the note of the one that starts it.
template<class F> auto same(F&& f) { return [f = std::decay_t<F>(std::forward<F>(f)), t = town](auto&&... a) mutable { const At here(t); f(std::forward<decltype(a)>(a)...); }; }
}
inline void* ftl_mmap(void* at, size_t n, int may, int how, int file, off_t from) { const int t = ftl_place::town; const ftl_place::At store(ftl_place::none); return placeMap(t, at, n, may, how, file, from); }
inline int ftl_munmap(void* p, size_t n) { return placeUnmap(ftl_place::town, p, n); }
inline size_t ftl_fread(void* to, size_t size, size_t n, std::FILE* f) { return placeRead(to, size, n, f); }
// The system writes nothing into a page on its way to the file, it refuses. So first into memory that is not in the store.
inline ssize_t ftl_read(int file, void* to, size_t n) {
    char room[16384];
    const ssize_t got = ::read(file, room, n < sizeof room ? n : sizeof room);
    if (got > 0) std::memcpy(to, room, size_t(got));
    return got;
}
namespace std { using ::ftl_fread; }
#ifndef FTL_STORE
#define fread ftl_fread
#endif
// A call of a function that another part has, see order.cpp: out of the scene to the traffic, a cable or the controls, which have no store, or to the scene.
#ifdef FTL_AWAY
#define ftl_away(...) (ftl_place::At(ftl_place::FTL_AWAY), __VA_ARGS__)
#else
#define ftl_away(...) __VA_ARGS__
#endif
#ifdef FTL_PLACE
#define mmap ftl_mmap
#define mmap64 ftl_mmap
#define munmap ftl_munmap
#endif
