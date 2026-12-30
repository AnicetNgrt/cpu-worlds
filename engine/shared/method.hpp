// What a drawing method gives. Triangles and voxels both implement this while they are compared.
#pragma once
#include "../test/standin.hpp"
#include "picture.hpp"
#include "scene.hpp"
namespace cw {
struct View { Camera camera; V3 sun; float hour; float exposure; };  // sun: unit vector toward the sun
struct Method {
  virtual ~Method() = default;
  // Once. Everything that depends on the objects only (levels of detail, trees of lamps) is built here or read from `cache`.
  virtual void open(Standin& world, const Scene& scene, const std::string& cache, Pool& pool) = 0;
  // Draws these tiles of the picture. Any set of tiles gives the same pixels as the whole picture does. All threads work through the pool.
  virtual void draw(const View& view, const std::vector<Rect>& tiles, Picture& out, Pool& pool) = 0;
  virtual int square() const { return 64; }  // the smallest square it draws without extra work: 64, or 32 when quarters cost a quarter. 32 lets many VMs share a costly spot
  virtual size_t memory() const = 0;  // bytes held between pictures
};
Method* make_method();  // each method's library has one
}  // namespace cw
