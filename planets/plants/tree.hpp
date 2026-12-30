// Trees grown year by year: shoots compete for light, as in Palubicki and others 2009, "Self-organizing tree models", but each branch lives from its own light.
#pragma once
#include "shape.hpp"
namespace cw::plants {
enum Leaf : uint8_t { BROAD, NEEDLES };
struct Three { float v[3]; float operator[](int i) const { return v[i]; } };
struct Species {
#define FIELD(type, name, ...) type name;
#include "species.def"
#undef FIELD
};
inline constexpr Species TREES[] = {
#define TREE(...) {__VA_ARGS__},
#include "species.def"
#undef TREE
};
struct Site { float tallest = 20, crowd = 0; };  // greatest height the water and soil allow, m. crowd: 0 alone, 1 in a closed wood
struct Node { F3 at; float radius; int parent; uint16_t born; uint8_t order : 7, main : 1; uint8_t open; };  // open: light from the sky among the leaves, 0-255. A piece of wood from the parent's point to this one; parents come first
struct Tree { const Species* kind; int years; uint64_t seed; std::vector<Node> wood; };
Tree grow(const Species&, uint64_t seed, int years, Site);
// keep: share of leaves kept. Those that stay grow so that the leaf area stays the same. thinnest: wood under this radius is left out, m.
Mesh shape(const Tree&, float keep, float thinnest);
}  // namespace cw::plants
