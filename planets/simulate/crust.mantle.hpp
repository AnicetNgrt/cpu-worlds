// The slow flow of a rocky mantle in three dimensions. It grows from a tiny disturbance and drags the plates above it.
// Flow: Stokes equations for rock whose viscosity changes with depth, solved exactly for each spherical harmonic
// (Hager and O'Connell 1981). Heat: carried by the flow, led through the surface, made inside by radioactive decay.
// Plates: rigid caps, turning so that the drag of the mantle on each of them is zero (Gable, O'Connell and Travis 1991).
// Units here: metres, years, pascals, kelvin.
#pragma once
#include <algorithm>
#include <vector>
#include "../state/sphere.hpp"
namespace cw {
struct MantleRules {
  double radius, core, gravity;            // m, m, m/s2
  double density = 4000, expansion = 2e-5; // kg/m3, 1/K
  double conduct = 31.6;                   // heat diffusivity, m2/year (1e-6 m2/s)
  double surface = 300, inside = 1650, bottom = 2700;  // K
  double heating = 7e-8;                   // K/year from radioactive decay at the start; halves every 2.2 thousand million years
  double shield = 0.3;                     // share of the heat that still gets out through a continent
};

class Mantle {
 public:
  static constexpr int LMAX = 63, NLAT = 96, NLON = 192, NR = 48, POINTS = NLAT * NLON, COEFS = (LMAX + 1) * (LMAX + 1);
  std::vector<double> theta, weight;       // latitudes of the grid (angle from the north pole) and their share of the sphere
  std::vector<V3> dir, south, east;        // for each grid point: outward, southward, eastward
  std::vector<double> r;                   // depth levels, from the core to the surface
  std::vector<float> heat;                 // temperature [level][point]

  Mantle(const MantleRules& rules, uint64_t seed);
  int point(V3 d) const {                  // grid point nearest to a direction
    double t = std::acos(std::clamp(d.z, -1.0, 1.0)), p = std::atan2(d.y, d.x);
    int i = std::clamp(int(t / M_PI * NLAT), 0, NLAT - 1), j = int(std::floor(p / (2 * M_PI) * NLON + 0.5));
    return i * NLON + (j % NLON + NLON) % NLON;
  }
  double area(int point) const { return weight[point / NLON] * 2 * M_PI / NLON * R.radius * R.radius; }
  // The speed the surface would have if it could flow freely, m/year.
  std::vector<V3> free_flow() const;
  // Turning speeds (1/year) of plates given as shares[plate][point], with extra outside pushes: `force` (3 torques per plate, N m)
  // and `link` (how strongly each pair of torques resists each pair of turning speeds, 3P x 3P).
  std::vector<V3> plate_speeds(const std::vector<std::vector<float>>& shares, const std::vector<double>& force, const std::vector<double>& link) const;
  // Moves the heat on by `years` under a surface moving at v. `continent` is the share of thick continent at each point.
  void step(double years, double age, const std::vector<V3>& v, const std::vector<float>& continent);

 private:
  MantleRules R;
  std::vector<double> P, Q, S;             // Legendre functions, their slope, and m/sin times them: [lat][coef without sign of m]
  std::vector<double> cosm, sinm;
  std::vector<double> gu, gv, su, sv, sw, kp, kt, sb, vf;  // answers of the flow for each harmonic; see build()
  static int at(int l, int m) { return l * (l + 1) + m; }  // m < 0 holds the sine part
  static int tri(int l, int m) { return l * (l + 1) / 2 + m; }
  void build();
  void scalar_to(const float* f, double* c) const;
  void vector_to(const std::vector<V3>& v, double* pol, double* tor) const;
  void flow_from(const double* u, const double* v, const double* w, float* ur, float* us, float* ue) const;
  std::vector<double> weights() const;     // density differences for each harmonic and level, as force per volume
};
}  // namespace cw
