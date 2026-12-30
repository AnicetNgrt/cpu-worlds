// A tiny fly camera, only until platform/play/game.h is on main. Then delete this file.
#pragma once
#include "../../contracts/frame.h"
#include "../../planets/state/sphere.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <string>

typedef struct { // copied from platform/play/game.h
  uint32_t number, buttons;
  double at;
  float move[3], turn[3], look[2], zoom, zooming;
} CpuwIntent;

class Game {
  struct Player {
    double pos[3]{}, q[4] = {0, 0, 0, 1}, zoom = 0;
    uint32_t planet = 0, heatmap = 0, min_vms = 1, max_vms = 20;
    CpuwIntent in{};
    uint64_t number = 0;
  };
  std::map<uint32_t, Player> players;
  double time = 0;

  static void turn(double *q, double x, double y, double z, double a) { // about the camera's own axis
    const double s = sin(a / 2), c = cos(a / 2), b[4] = {x * s, y * s, z * s, c};
    const double r[4] = {q[3] * b[0] + q[0] * b[3] + q[1] * b[2] - q[2] * b[1], q[3] * b[1] - q[0] * b[2] + q[1] * b[3] + q[2] * b[0],
                         q[3] * b[2] + q[0] * b[1] - q[1] * b[0] + q[2] * b[3], q[3] * b[3] - q[0] * b[0] - q[1] * b[1] - q[2] * b[2]};
    const double n = sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
    for (int i = 0; i < 4; i++) q[i] = r[i] / n;
  }
  static void rotate(const double *q, const double *v, double *o) {
    const double t[3] = {2 * (q[1] * v[2] - q[2] * v[1]), 2 * (q[2] * v[0] - q[0] * v[2]), 2 * (q[0] * v[1] - q[1] * v[0])};
    o[0] = v[0] + q[3] * t[0] + q[1] * t[2] - q[2] * t[1];
    o[1] = v[1] + q[3] * t[1] + q[2] * t[0] - q[0] * t[2];
    o[2] = v[2] + q[3] * t[2] + q[0] * t[1] - q[1] * t[0];
  }

public:
  void join(uint32_t id, const std::string &ticket) {
    Player &p = players[id];
    p.pos[2] = cw::RADIUS[0] * 2.5;
    std::istringstream s(ticket);
    Player t;
    if (s >> t.planet >> t.pos[0] >> t.pos[1] >> t.pos[2] >> t.q[0] >> t.q[1] >> t.q[2] >> t.q[3] >> t.zoom && t.planet < CPUW_PLANETS) p = t;
  }
  void leave(uint32_t id) { players.erase(id); }
  std::string ticket(uint32_t id) { // enough to go on in another process
    Player &p = players[id];
    std::ostringstream s;
    s.precision(17);
    s << p.planet;
    for (double v : p.pos) s << ' ' << v;
    for (double v : p.q) s << ' ' << v;
    s << ' ' << p.zoom;
    return s.str();
  }
  void input(uint32_t id, const CpuwIntent &in) {
    Player &p = players[id];
    p.in = in;
    const double k = M_PI / 3 * exp2(-p.zoom);
    turn(p.q, 0, 1, 0, -in.look[0] * k);
    turn(p.q, 1, 0, 0, in.look[1] * k);
    p.zoom = std::clamp(p.zoom + double(in.zoom), 0.0, log2(1000.0));
  }
  void command(uint32_t id, const std::string &text) {
    Player &p = players[id];
    std::istringstream s(text);
    std::string what;
    s >> what;
    if (what == "heatmap") s >> p.heatmap;
    if (what == "vms") s >> p.min_vms >> p.max_vms;
    if (what == "go") {
      double height = 0;
      uint32_t planet = 0;
      if (s >> planet >> height && planet < CPUW_PLANETS) {
        p.planet = planet, p.pos[0] = p.pos[1] = 0, p.pos[2] = cw::RADIUS[planet] + height, p.zoom = 0;
        p.q[0] = p.q[1] = p.q[2] = 0, p.q[3] = 1;
        if (height < 1e6) turn(p.q, 1, 0, 0, 1.45);
      }
    }
  }
  void step(double dt) {
    time += dt;
    for (auto &[id, p] : players) {
      const double R = cw::RADIUS[p.planet], r = sqrt(p.pos[0] * p.pos[0] + p.pos[1] * p.pos[1] + p.pos[2] * p.pos[2]);
      const double speed = std::max(r - R, 2.0) * (p.in.buttons & 1 ? 3 : 1);
      const double v[3] = {p.in.move[0], p.in.move[1], -p.in.move[2]}, k = dt * exp2(-p.zoom);
      turn(p.q, 0, 1, 0, -p.in.turn[0] * k);
      turn(p.q, 1, 0, 0, p.in.turn[1] * k);
      turn(p.q, 0, 0, 1, -p.in.turn[2] * dt);
      p.zoom = std::clamp(p.zoom + p.in.zooming * 2.5 * dt, 0.0, log2(1000.0));
      double w[3];
      rotate(p.q, v, w);
      for (int i = 0; i < 3; i++) p.pos[i] += w[i] * speed * dt;
      const double now = sqrt(p.pos[0] * p.pos[0] + p.pos[1] * p.pos[1] + p.pos[2] * p.pos[2]);
      if (now < R + 1.7)
        for (double &x : p.pos) x *= (R + 1.7) / now;
    }
  }
  void camera(uint32_t id, CpuwCamera &c) {
    Player &p = players[id];
    c.planet = p.planet, c.number = ++p.number, c.time = time;
    for (int i = 0; i < 3; i++) c.pos[i] = p.pos[i];
    for (int i = 0; i < 4; i++) c.rot[i] = p.q[i];
    c.fov_y = 2 * atan(tan(M_PI / 6) * exp2(-p.zoom));
    c.world = 1, c.heatmap = p.heatmap, c.min_vms = p.min_vms, c.max_vms = p.max_vms, c.mover_count = 0;
  }
  std::string status(uint32_t id) { // JSON fields for the line on screen
    Player &p = players[id];
    std::ostringstream s;
    s << "\"planet\":" << p.planet << ",\"height\":" << sqrt(p.pos[0] * p.pos[0] + p.pos[1] * p.pos[1] + p.pos[2] * p.pos[2]) - cw::RADIUS[p.planet]
      << ",\"zoom\":" << exp2(p.zoom);
    return s.str();
  }
  size_t count() const { return players.size(); }
};
