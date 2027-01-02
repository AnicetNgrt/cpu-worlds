// Resolve a painted pixel from a square of lit rays. A depth discontinuity
// contributes its nearest ray to the frame-wide choice. Depth stays in the
// cluster. Only the chosen sample indices go to the page.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace depth_edges {
using Bytes = std::vector<uint8_t>;
struct Edge {
  float metres;
  uint32_t sample; // output pixel times the area of its square, plus the row-major offset in that square
};
static_assert(sizeof(Edge) == 8);

template<unsigned Side>
inline void find(std::vector<Edge> &edges, const float *depth, unsigned x, unsigned y,
                 unsigned w, unsigned h, unsigned width, float slope) {
  constexpr unsigned area = Side * Side;
  const unsigned row = width / Side;
  for (unsigned v = 0; v < h; v += Side) {
    uint32_t pixel = ((y + v) / Side) * row + x / Side;
    for (unsigned u = 0; u < w; u += Side, ++pixel) {
      const float *d = depth + v * w + u;
      float front = d[0], back = front;
      unsigned offset = 0;
      // Eight samples form a ring around the center of a 3 by 3 grid.
      for (unsigned k = 1; k < area; ++k) {
        if constexpr (Side == 3) if (k == 4) continue;
        const float z = d[(k / Side) * w + k % Side];
        if (z < front) front = z, offset = k;
        back = std::max(back, z);
      }
      // Reject unrecorded rays, tiny numerical steps and smooth receding planes.
      if (front > 0 && std::isfinite(back) && back - front > std::max(.004f, front * slope))
        edges.push_back({front, pixel * area + offset});
    }
  }
}

// The dealer splits pieces only between complete squares. A worker sends
// a count and the candidates after the strip planes, before any light.
inline void write(Bytes &out, const float *depth, unsigned x, unsigned y, unsigned w, unsigned h,
                  unsigned width, unsigned height, float tanHalf, unsigned side) {
  thread_local std::vector<Edge> edges;
  edges.clear();
  const float slope = std::max(.01f, 6.f * tanHalf * (side - 1) / height);
  if (side == 2) find<2>(edges, depth, x, y, w, h, width, slope);
  if (side == 3) find<3>(edges, depth, x, y, w, h, width, slope);
  if (side == 4) find<4>(edges, depth, x, y, w, h, width, slope);
  const auto at = out.size();
  const uint32_t count = uint32_t(edges.size());
  out.resize(at + 4 + count * sizeof(Edge));
  std::memcpy(out.data() + at, &count, 4);
  if (count) std::memcpy(out.data() + at + 4, edges.data(), count * sizeof(Edge));
}

inline bool read(const Bytes &body, size_t &at, size_t limit, std::vector<Edge> &edges) {
  if (at > body.size() || body.size() - at < 4) return false;
  uint32_t count;
  std::memcpy(&count, body.data() + at, 4);
  const size_t size = size_t(count) * sizeof(Edge);
  if (count > limit || size > body.size() - at - 4) return false;
  const auto first = edges.size();
  edges.resize(first + count);
  if (count) std::memcpy(edges.data() + first, body.data() + at + 4, size);
  at += size + 4;
  return true;
}

// Partition once, after accepting the first copy of every piece. Comparing
// indices on a tie makes the result independent of the order VMs finished.
inline void select(Bytes &out, std::vector<Edge> &edges, unsigned percent) {
  const uint32_t count = uint32_t(edges.size());
  const size_t take = (size_t(count) * percent + 99) / 100;
  if (take < count) {
    std::nth_element(edges.begin(), edges.begin() + take, edges.end(), [](Edge a, Edge b) {
      return a.metres == b.metres ? a.sample < b.sample : a.metres < b.metres;
    });
  }
  const size_t at = out.size();
  out.resize(at + 4 + 4 * take);
  std::memcpy(out.data() + at, &count, 4);
  for (size_t i = 0; i < take; ++i) std::memcpy(out.data() + at + 4 + 4 * i, &edges[i].sample, 4);
}
} // namespace depth_edges
