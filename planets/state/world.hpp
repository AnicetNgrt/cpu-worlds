// A whole planet as plain arrays on disk, one float for each cell of one level. The simulations read and write these.
// Folder: <data>/<planet>/<level>/<field>.f32, cell number = face * n * n + y * n + x, n = 256 << level.
// Fields with a name from layers.def use the unit of layers.def. Other fields are listed in simulate/README.md.
#pragma once
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <filesystem>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include "sphere.hpp"
namespace cw {
struct Grid {
  Planet planet; int level; int64_t n, cells; double radius;
  Grid(Planet p, int l) : planet(p), level(l), n(int64_t(256) << l), cells(6 * n * n), radius(RADIUS[p]) {}
  Cell cell(int64_t i) const { return {int(i / (n * n)), i % n, i / n % n}; }
  int64_t index(Cell c) const { return (c.face * n + c.y) * n + c.x; }
  // Neighbours 0..7: east side first, then turning toward +y: (1,0) (1,1) (0,1) (-1,1) (-1,0) (-1,-1) (0,-1) (1,-1).
  // At the 8 cube corners one neighbour is given twice.
  static constexpr int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  int64_t neighbour(int64_t i, int k) const {
    int64_t x = i % n, y = i / n % n;
    if (x > 0 && y > 0 && x < n - 1 && y < n - 1) return i + DY[k] * n + DX[k];
    return index(wrap(n, {int(i / (n * n)), x + DX[k], y + DY[k]}));
  }
  V3 middle(int64_t i) const { return cell_direction(n, cell(i)); }  // unit vector
  // A point inside the cell, moved off the middle, so that rivers and cracks do not follow the grid. It belongs to the cell for ever.
  V3 point(int64_t i) const {
    Cell c = cell(i);
    double u = c.x + 0.5 + 0.4 * disturbance(101 + level, c.face, c.x, c.y), v = c.y + 0.5 + 0.4 * disturbance(201 + level, c.face, c.x, c.y);
    return direction(c.face, 2 * u / n - 1, 2 * v / n - 1);
  }
  double area(int64_t i) const {  // m2
    Cell c = cell(i); const double q = 0.78539816339744830962; double a = std::tan(q * ((2 * c.x + 1) / double(n) - 1)), b = std::tan(q * ((2 * c.y + 1) / double(n) - 1)), w = 2 * q / n * radius;
    return w * w * (1 + a * a) * (1 + b * b) / std::pow(1 + a * a + b * b, 1.5);
  }
  static double latitude(V3 d) { return std::asin(d.z); }  // radians
  static V3 east(V3 d) { double r = std::hypot(d.x, d.y); return r < 1e-12 ? V3{0, 1, 0} : V3{-d.y / r, d.x / r, 0}; }
  static V3 north(V3 d) { return cross(d, east(d)); }
};

class World {
 public:
  Grid grid;
  World(std::string data, Planet p, int level) : grid(p, level), folder(data + "/" + NAME[p] + "/" + std::to_string(level)) { std::filesystem::create_directories(folder); }
  ~World() { for (auto& [name, f] : open) munmap(f.data(), f.size_bytes()); }
  World(const World&) = delete; World& operator=(const World&) = delete;
  bool has(const std::string& name) const { return std::filesystem::exists(path(name)); }
  std::span<float> field(const std::string& name) {  // opens the file, or makes it filled with zeros
    if (auto it = open.find(name); it != open.end()) return it->second;
    size_t bytes = size_t(grid.cells) * 4; int fd = ::open(path(name).c_str(), O_RDWR | O_CREAT, 0644); struct stat s;
    if (fd < 0 || fstat(fd, &s) || (s.st_size && size_t(s.st_size) != bytes) || (!s.st_size && ftruncate(fd, off_t(bytes)))) throw std::runtime_error("cannot open " + path(name));
    void* p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); close(fd);
    if (p == MAP_FAILED) throw std::runtime_error("cannot map " + path(name));
    return open[name] = {static_cast<float*>(p), size_t(grid.cells)};
  }
  std::string path(const std::string& name) const { return folder + "/" + name + ".f32"; }
 private:
  std::string folder; std::map<std::string, std::span<float>> open;
};
}  // namespace cw
