// The strips of a picture on their way from a worker to the joiner: 4:2:0 without loss.
// {tag, w, h, bytes of Y, U and V}, the three planes, optional depth edges (depth-edges.hpp), then the lights of the strip, each as {bytes, record}.
#pragma once
#include "packed420.hpp"
#include <cstdint>
#include <cstring>
#include <vector>

namespace strip {
using Byte = uint8_t;
constexpr uint32_t plain = 0x31574152u; // RAW1: the planes as they are. packed420::magic: packed

// Takes the planes without gaps.
inline void write(std::vector<Byte> &out, const Byte *planes, unsigned w, unsigned h) {
  const unsigned n = w * h * 3 / 2;
  if (packed420::available()) {
    out.resize(packed420::bound(n));
    const unsigned size = packed420::pack(planes, out.data(), w, h);
    if (size < n) return out.resize(size);
  }
  const packed420::Header head{plain, uint16_t(w), uint16_t(h), {w * h, w * h / 4, w * h / 4}};
  out.resize(sizeof head + n);
  std::memcpy(out.data(), &head, sizeof head);
  std::memcpy(out.data() + sizeof head, planes, n);
}

inline void light(std::vector<Byte> &out, const std::vector<Byte> &record) {
  if (record.empty()) return;
  const uint32_t n = uint32_t(record.size());
  out.insert(out.end(), reinterpret_cast<const Byte *>(&n), reinterpret_cast<const Byte *>(&n) + 4);
  out.insert(out.end(), record.begin(), record.end());
}

// Planes without gaps into `tight`. Returns where the lights begin, or 0 if this is no whole strip.
inline size_t read(const Byte *in, size_t size, unsigned &w, unsigned &h, std::vector<Byte> &tight) {
  packed420::Header head;
  if (size < sizeof head) return 0;
  std::memcpy(&head, in, sizeof head);
  w = head.w;
  h = head.h;
  const size_t end = sizeof head + size_t(head.length[0]) + head.length[1] + head.length[2], n = size_t(w) * h * 3 / 2;
  if (end > size || w < 32 || w > 1920 || w % 16 || h < 32 || h > 1080 || h % 2) return 0;
  tight.resize(n + 64);
  if (head.tag == plain) {
    if (end != sizeof head + n) return 0;
    std::memcpy(tight.data(), in + sizeof head, n);
    return end;
  }
  if (!packed420::available() || !packed420::valid(in, unsigned(end), w, h)) return 0;
  const Byte *from = in + sizeof head;
  Byte *to = tight.data();
  for (int k = 0; k < 3; k++) {
    const unsigned d = k ? 2 : 1;
    packed420::restore<false>(from, to, 0, w / d, h / d);
    from += head.length[k];
    to += size_t(w / d) * (h / d);
  }
  return end;
}
} // namespace strip
