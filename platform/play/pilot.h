// How one player moves. A pure function of its state, what it knows about empty space, and time.
#pragma once
#include "air.h"
namespace play {
struct Pilot {
  enum Mode { FLY, LAND, WALK };
  static constexpr size_t MOST_QUESTIONS = 12;
  int planet = 0; Mode mode = FLY;
  Vec pos; Quat rot; double zoom = 0;  // doublings
  Vec vel;            // against what carries the player
  Vec carry;          // speed of what carries it, zero on solid ground
  double pace = 0;    // logarithm of the flying speed
  double legs = 0;    // height of the eye above the floor. 0: not known yet
  double up_held = 0, pushing = 0, trapped = 0;  // seconds
  bool grounded = false, swimming = false, resting = false;
  double sea = 0;     // the water's surface as metres from the planet's centre. 0: no water here
  bool wet = false;   // there is water below or around, even if its surface was not seen yet
  Vec flow;           // speed of the water
  double spin = 0;    // of the floor about the local up, radians per second
  double floor = INFINITY;  // metres below the eye, if known
  Vec safe;           // last place with room around it
  CpuwIntent held{};

  void take(const CpuwIntent&);  // buttons, turning and zooming act at once
  void step(double dt, double now, const Air&, const Planets&);
  double fov() const;
  Vec wish() const;              // direction and share of the speed the player asks for
  size_t questions(double now, double ahead, const Air&, std::array<Vec, MOST_QUESTIONS>&) const;

 private:
  void turn(double right, double up, double roll);
  void keep_level(Vec before, double dt);
  void fly(double dt, double now, const Air&);
  void walk(double dt, double now, const Air&, double gravity);
  void look_for_water(double dt, double now, const Air&);
  void get_out(double dt, double now, const Air&, const Ball& in, double room);
  double upright = 0;  // 0 in open space, 1 near the ground
  void find_upright(const Planets&);
};
struct Floor { double depth; bool found; const Ball* ball; Vec n; };  // n: the way up from it
Floor floor_below(const Air&, Vec eye, Vec up, double reach, double now);
}  // namespace play
