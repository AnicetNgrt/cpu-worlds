// What the dealer and the drawing VMs say to each other. All numbers are little endian.
// A VM connects and says Hello. The dealer names a picture with Look, then asks for pieces of it with Draw. Answers come in any order.
// Before the answer the VM says when a thread begins a piece: so the dealer knows how many still wait there.
// A VM remembers the last `known` pictures that it was told. For an older one it needs another Look.
#pragma once
#include <cstdint>
#include <cstddef>

namespace pieces {
constexpr uint32_t magic = 0x31434550; // PEC1
struct Hello { uint32_t magic, cores, number; }; // number: by which the gateway knows this VM
enum Kind : uint32_t { look = 1, draw, forget };
struct Order { // to the VM
  uint32_t kind, picture;   // picture: a number that only grows, over all players
  uint16_t x, y, w, h;      // draw, forget: the piece. w is a multiple of 16, h is even, both at least 32
  uint32_t size;            // look: bytes that follow: the state of the world it needs, then the camera.
                            // draw: what the piece holds. 0: the colours of all its pixels, then its lights. Other numbers are free for depths and for a part of the pixels
};
static_assert(sizeof(Order) == 20);
struct Answer { // to the dealer
  uint32_t size;            // bytes that follow: the piece as strip.hpp writes it, then its lights. 0: not drawn, the world has moved on
                            // begun: no bytes follow, a thread has it now
  uint32_t picture;
  uint16_t x, y, w, h;
  uint32_t cpu;             // us that threads worked on it
  uint32_t idle;            // us, all threads together, without anything to draw since the answer before
  uint32_t view;            // sum() of the Look that it was drawn for. The dealer takes no piece of another view
};
static_assert(sizeof(Answer) == 28);
constexpr uint32_t largest = 16u << 20, begun = ~0u;
constexpr size_t known = 64;
constexpr size_t camera = 736; // bytes at the end of a Look
constexpr size_t own = 32 + camera; // before the camera: the asteroids and ice near it. What comes before that is the state of the world, one for all players
inline uint32_t sum(const void *state, size_t n, uint32_t h = 2166136261u) { // FNV-1a
  for (auto *p = static_cast<const uint8_t *>(state); n--;) h = (h ^ *p++) * 16777619u;
  return h;
}
} // namespace pieces
