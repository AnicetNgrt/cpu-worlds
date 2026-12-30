#include "pilot.h"
namespace play {
namespace {
constexpr double WIDE = 60 * DEG, MOST_ZOOM = 9.965784284662087;  // log2(1000)
constexpr double HARD = 0.10;   // the eye is never closer to a surface than this
constexpr double SOFT = 0.25;   // and is slowed and led along the surface before it gets this close
constexpr double LEG = 0.05, STEP = 0.5, CLIMB = 1.4, TALL = 1.7, LOW = 0.35, HEAD = 0.15;  // HEAD: above the eye
constexpr double GENTLE = 0.06; // seconds over which it stops when nothing is known ahead
constexpr double FLAT = 0.6;    // walkable: up to 53 degrees

// Takes out of v what runs into surfaces that are close.
Vec keep_off(Vec v, Vec at, const Air& air, double now, double room, double hurry, double least_up, double most_up) {
  std::array<const Ball*, 24> wall; size_t n = 0; Vec up = unit(at);
  for (const Ball& b : air.all()) {
    if (n == wall.size()) break;
    if (b.kind == 2) continue;
    double h = b.height(at, now), tilt = dot(b.n, up);
    if (!air.tells(b, at, now) || tilt < least_up || tilt > most_up || std::fabs(now - b.t) > 0.5) continue;
    if (dot(v - b.speed, b.n) < -hurry * (h - room)) wall[n++] = &b;
  }
  for (int round = 0; round < 6; round++)
    for (size_t i = 0; i < n; i++) {
      double allowed = std::min(-hurry * (wall[i]->height(at, now) - room), 3.0), into = dot(v - wall[i]->speed, wall[i]->n);
      if (into < allowed) v += wall[i]->n * (allowed - into);
    }
  return v;
}

// Goes as far as empty space is known, along the surface where it cannot go straight. Returns the speed it really had.
Vec go(Vec& pos, Vec v, double dt, double now, const Air& air) {
  Vec start = pos; double left = dt;
  for (int turn = 0; turn < 3 && left > 0; turn++) {
    double speed = length(v); if (speed < 1e-6) break;
    Vec dir = v * (1 / speed); double want = speed * (left + GENTLE);
    Air::Way w = air.way(pos, dir, want, HARD, now);
    double s = std::min(speed * left, w.length < want ? w.length * ease(left, GENTLE) : want);
    pos += dir * s; left -= s / speed;
    if (!w.last || w.last->kind == 2 || dot(w.last->n, dir) >= 0) break;
    v = without(v, w.last->n);
  }
  return (pos - start) * (1 / dt);
}
}  // namespace

Floor floor_below(const Air& air, Vec eye, Vec up, double reach, double now) {
  Air::Way w = air.way(eye, -up, reach, LEG, now, false);
  if (!w.inside) return {0, false, nullptr, up};
  Vec end = eye - up * w.length; const Ball* by = nullptr; double least = 0.25, down = 0;
  if (w.length < reach) for (const Ball& b : air.all()) {
    if (b.kind == 2) continue;
    double tilt = dot(b.n, up); if (tilt < 0.2 || length(end - b.centre(now)) > b.d + 0.02) continue;
    double h = b.height(end, now) / tilt, old = length(b.speed) > 0 ? 0.2 * std::fabs(now - b.t) : 0;  // of what moves, the latest news
    if (h + old < least && h > -0.05) least = h + old, down = h, by = &b;
  }
  if (by) return {w.length + down, true, by, by->n};
  // Under water, down to where the engine says the bed is. That needs no empty balls: they end at the surface of a puddle.
  const Ball* wet = air.water(end, now, false);
  if (wet && wet->bed > 0 && length(without(end - wet->p, up)) < 0.5) {
    double bed = length(eye) - length(wet->p) + wet->bed, top = wet->level > 0 ? length(eye) - wet->level : bed - 0.3;
    if (w.length > top - 0.3 && bed > w.length - 0.3) return bed < reach ? Floor{bed, true, wet, up} : Floor{INFINITY, false, nullptr, up};
  }
  if (w.length >= reach) return {INFINITY, false, nullptr, up};
  return {w.length + LEG, false, nullptr, up};
}

double Pilot::fov() const { return 2 * std::atan(std::tan(WIDE / 2) / std::exp2(zoom)); }

void Pilot::take(const CpuwIntent& in) {
  auto one = [](float v) { return std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0.f; };
  uint32_t pressed = in.buttons & ~held.buttons; held = in;
  for (float& v : held.move) v = one(v);
  for (float& v : held.turn) v = one(v);
  held.zooming = one(in.zooming);
  if (std::isfinite(in.look[0]) && std::isfinite(in.look[1])) turn(in.look[0] * fov(), in.look[1] * fov(), 0);
  if (std::isfinite(in.zoom)) zoom = std::clamp(zoom + in.zoom, 0., MOST_ZOOM);
  if (pressed & CPUW_LAND) {
    if (mode == WALK && !(sea > 0 && length(pos) < sea)) vel += unit(pos) * 2, mode = FLY;
    else if (mode != WALK) mode = mode == FLY ? LAND : FLY;
  }
}

void Pilot::find_upright(const Planets& all) {
  double r = all[planet].radius, h = std::max(length(pos) - r, 1.) / r;
  upright = 1 - smoothstep(std::log(h / 0.15) / std::log(2 / 0.15));
}

void Pilot::turn(double right, double up, double roll) {
  if (right == 0 && up == 0 && roll == 0) return;
  Vec y = rotate(rot, {0, 1, 0}), u = unit(pos); double side = dot(y, u) < 0 ? -1 : 1;
  if (upright > 0.3) {  // near the ground, looking up stops at the zenith and down at the feet, and never turns over
    double most = 89.5 * DEG, now = std::atan2(dot(rotate(rot, {0, 0, -1}), u), dot(y, u));
    up = std::clamp(now + up, std::min(-most, now), std::max(most, now)) - now;
  }
  Vec axis = unit(y * (1 - upright) + u * (side * upright));
  rot = unit(about(axis, -right) * rot * about({1, 0, 0}, up) * about({0, 0, 1}, -roll));
}

// The horizon stays level, and bends with the planet, the more the nearer.
void Pilot::keep_level(Vec before, double dt) {
  Vec u = unit(pos), axis = cross(before, u); double s = length(axis);
  if (s > 0) rot = unit(about(axis * (1 / s), std::asin(std::min(s, 1.)) * upright) * rot);
  if (held.turn[2] != 0 || upright == 0) return;
  double x = dot(rotate(rot, {1, 0, 0}), u), y = dot(rotate(rot, {0, 1, 0}), u), off = std::atan2(x, y);
  if (std::fabs(off) > 1e-9) rot = unit(rot * about({0, 0, 1}, -off * ease(dt, 0.2 / (upright * (x * x + y * y) + 1e-9))));
}

Vec Pilot::wish() const {
  Vec x = rotate(rot, {1, 0, 0}), y = rotate(rot, {0, 1, 0}), f = rotate(rot, {0, 0, -1}), u = unit(pos), w;
  if (mode == FLY) {
    double side = dot(y, u) < 0 ? -1 : 1;
    w = x * held.move[0] + unit(y * (1 - upright) + u * (side * upright)) * held.move[1] + f * held.move[2];
  } else {
    Vec ahead = unit(cross(u, unit(without(x, u))));
    w = without(x, u) * held.move[0] + ahead * held.move[2];
    if (mode == LAND) w = w * 0.5 - u;
  }
  double l = length(w); return l > 1 ? w * (1 / l) : w;
}

void Pilot::fly(double dt, double now, const Air& air) {
  Vec u = unit(pos); double d = air.room(pos, now);
  if (sea > 0) d = std::min(d, std::max(std::fabs(length(pos) - sea), 2.));  // low over water, its surface sets the speed
  double scale = std::log(1.5 * d + 6 * d / (d + 1.5) + 0.1);
  pace += (scale - pace) * ease(dt, scale > pace ? 0.25 : 0.12);
  bool fast = held.buttons & CPUW_FAST, slow = held.buttons & CPUW_SLOW;
  vel += (wish() * (std::exp(pace) * (fast ? 4 : slow ? 0.2 : 1)) - vel) * ease(dt, 0.1);
  if (length(vel) < 1e-4 * std::min(1., d + 0.1) && length(wish()) == 0) vel = {};
  carry = carry * (1 - ease(dt, 1));
  vel = keep_off(vel + carry, pos, air, now, SOFT, fast ? 4 : 3, -1, 1) - carry;
  vel = go(pos, vel + carry, dt, now, air) - carry;
  grounded = swimming = false;
  bool down = mode == LAND || held.move[1] < -0.5;
  Floor f = down ? floor_below(air, pos, u, 3, now) : Floor{INFINITY, false, nullptr, u};
  floor = f.depth;
  bool in = sea > 0 && length(pos) < sea + (mode == LAND ? 1 : -0.1);  // into the water
  if (in) mode = WALK, legs = TALL, up_held = held.move[1] > 0.5 ? -INFINITY : 0, pushing = 0;
  else if (f.found && f.depth < (mode == LAND ? 2.5 : 1.75)) mode = WALK, legs = f.depth, up_held = 0, pushing = 0;
}

// Where the water's surface is here. Swimming up from a place where it was never seen, it is still unknown.
void Pilot::look_for_water(double dt, double now, const Air& air) {
  const Ball* b = air.water(pos, now, false); wet = b && b->bed > 0;
  if (!wet) { sea = 0; return; }
  if (const Ball* s = air.water(pos, now, true)) sea = sea == 0 || std::fabs(sea - s->level) > 0.5 ? s->level : sea + (s->level - sea) * ease(dt, 0.05), flow = without(s->flow, unit(pos));
}

void Pilot::walk(double dt, double now, const Air& air, double gravity) {
  Vec u = unit(pos); bool fast = held.buttons & CPUW_FAST, slow = held.buttons & CPUW_SLOW;
  double down_speed = std::max(0., -dot(vel, u)), reach = TALL + STEP + down_speed * 0.15;
  Floor f = floor_below(air, pos, u, reach, now);
  if (legs == 0) { if (!f.found && f.depth != INFINITY) return; legs = std::min(f.depth, TALL); }
  bool was = grounded; grounded = f.depth < legs + 0.12; floor = f.depth;

  // Water: carried by what is under it, slowed by its drag. Air in the lungs gets smaller with depth, so a diver
  // floats at the surface, hangs still at about 3 m, and below that sinks slowly to the bed.
  double deep = sea > 0 ? sea - length(pos) : wet ? 10 : -INFINITY;  // of the eye
  double soaked = std::clamp((deep + std::min(f.depth, TALL)) / (TALL + HEAD), 0., 1.), lungs = std::max(deep, 0.);
  double lift = soaked * (1.05 - 0.13 * (1 - 1 / (1 + lungs / 4)) + 0.14 * std::exp(-lungs / 0.4));
  bool under = deep > 0; swimming = soaked > 0.6;
  Vec want = wish(), stroke; double weight = gravity * (1 - lift);
  if (swimming) {
    Vec x = rotate(rot, {1, 0, 0}), ahead = rotate(rot, {0, 0, -1}); stroke = x * held.move[0] + ahead * held.move[2] + u * held.move[1];
    if (double l = length(stroke); l > 1) stroke = stroke * (1 / l);
    if (double out = dot(stroke, u); !under && out > 0) stroke += u * (-0.7 * out);  // arms cannot lift the chest out
    if (grounded && dot(stroke, u) < 0.45) stroke = {}; else want = {};  // on the bed: walk, until going up
  }

  // A floor that turns: its speed at one spot against a spot a hand's width beside, at the same moment.
  bool rides = f.found && f.ball->kind != 2 && length(f.ball->speed) > 0; Vec spot = rides ? f.ball->centre(now) - f.ball->n * f.ball->d : Vec{};
  if (!rides) spin = 0; else for (const Ball& b : air.all()) {
    Vec c = b.centre(now) - b.n * b.d - spot; double wide = dot(c, c);
    if (b.kind != f.ball->kind || b.t != f.ball->t || wide < 0.04 || wide > 0.5 || std::fabs(dot(c, b.n)) > 0.01 || dot(b.n, f.ball->n) < 0.99) continue;
    Vec more = b.speed - f.ball->speed; double w = dot(u, cross(c, more)) / wide;
    spin = length(more - cross(u, c) * w) < 0.1 * length(more) ? w : 0; break;  // else it is another floor
  }
  Vec below = rides ? f.ball->speed + cross(u, pos - u * f.depth - spot) * spin : f.found && f.ball->kind != 2 ? Vec{} : swimming || !grounded ? carry : Vec{};
  double target = held.move[1] < 0 && !(swimming && !grounded) ? TALL + (TALL - LOW) * held.move[1] : TALL;
  legs += (target - legs) * ease(dt, 0.12);

  double rise = dot(vel, u); Vec flat = without(vel, u);
  if (held.move[1] <= 0.5) up_held = 0; else up_held = deep > 0.3 ? -INFINITY : up_held + dt;  // coming up from a dive does not take off
  if (up_held > 0 && up_held <= dt * 1.5 && (grounded || was) && !swimming) rise = 4.5;  // jump
  if (up_held > 0.4) { mode = FLY; return fly(dt, now, air); }                         // keep holding: fly

  // Standing or floating still is perfectly still, or a zoomed picture would shake.
  bool calm = length(want) == 0 && length(stroke) == 0 && held.move[1] == 0 && length(carry) < 0.02 && (!swimming || length(flow) < 0.01);
  bool stands = f.found && f.ball->kind != 4 && length(f.ball->speed) == 0 && std::fabs(f.depth - legs) < (resting ? 0.03 : 0.004) && weight > 0 && std::fabs(rise) < 0.02 && length(flat) < 0.02;
  bool floats = swimming && !under && std::fabs(weight) < (resting ? 0.3 : 0.03) && std::fabs(rise) < 0.01 && length(flat) < 0.01;
  bool still = calm && (stands || floats);
  if (still) for (const Ball& b : air.all()) if (b.closing > 0 && b.kind != 2 && b.height(pos, now) < SOFT) still = false;
  if (still) { resting = true; vel = carry = {}; return; }
  resting = false;

  double speed = (fast ? 8 : slow ? 1 : 3) * std::clamp(legs / TALL, 0.4, 1.) * (1 - 0.55 * soaked);
  if (!swimming || grounded) flat += (want * speed - flat) * ease(dt, grounded ? 0.08 + 0.2 * soaked : 0.6);
  if (f.found && dot(f.n, u) < FLAT && grounded) flat += without(f.n, u) * (gravity * dt);  // too steep: slide down
  // The legs are a damped spring that can push, and pull no harder than the weight.
  // Where the floor is not known yet, it only stops falling.
  double w = 15, against = rise + dot(carry - below, u);
  double pull = f.depth == INFINITY ? -weight : (f.found ? w * w * (legs - f.depth) : 0) - 2 * w * against;
  pull = std::max(-weight, std::min(pull, against < -1 ? 300. : 60.));
  rise = std::min(rise + pull * dt, std::max(rise, dot(below - carry, u) + 5));
  if (soaked > 0) {
    // Arms and legs push as hard as the drag at the speed they can keep. The fast key follows the distance, like flying.
    double open = std::min(air.room(pos, now), std::max(deep, 0.));
    double keep = fast ? 4.5 + open : slow ? 0.6 : 1.8, thick = 3.4 / std::max(keep, 1.8);
    Vec go = flat + u * rise - (flow - without(carry, u)) + stroke * (thick * keep * keep * soaked * dt); double s = length(go), k = thick * soaked * dt;
    Vec slowed = go * ((std::sqrt(1 + 4 * k * s) - 1) / std::max(2 * k * s, 1e-12) * (1 - ease(dt, 0.5) * soaked));
    if (s > 1e-9) { rise = dot(slowed, u); if (!grounded || swimming) flat = length(want) > 0 || (grounded && length(stroke) == 0) ? flat : without(slowed, u) + flow - without(carry, u); }
  }
  if (grounded) carry += (below - carry) * ease(dt, 0.03); else carry = carry * (1 - ease(dt, 2 - 1.7 * soaked));

  // Pushing against something up to chest high climbs it. Other low walls stop the legs, though the eye would pass.
  Floor front = length(want) > 0 && f.found ? floor_below(air, pos + unit(want) * 0.35, u, reach, now) : f;
  double ledge = f.depth - front.depth; bool push = front.found && ledge > STEP && ledge < CLIMB && front.depth > LOW;
  pushing = push ? std::min(pushing + dt, 0.6) : std::max(0., pushing - dt); bool climbing = pushing > 0.25;
  double knee = std::min(f.depth, legs) - STEP - 0.05;
  if (!climbing) for (double k = 0.35; k < knee + 0.35; k += 0.35) flat = without(keep_off(flat + carry, pos - u * std::min(k, knee), air, now, 0.12, 6, -FLAT, FLAT) - carry, u);
  Vec v = keep_off(flat + u * rise + carry, pos, air, now, SOFT, 6, -1, 1);

  // Never up more than one step at once.
  Vec side = without(v, u); double run = length(side);
  if (run > 1e-4 && f.depth != INFINITY) {
    for (int turn = 0; turn < 2; turn++) {
      Vec there = pos + side * (dt + 0.01); Floor g = floor_below(air, there, u, reach, now);
      double up = f.depth - g.depth;
      if (up <= STEP || (climbing && up < CLIMB && g.depth > LOW)) break;
      Vec n = g.ball ? without(g.ball->n, u) : Vec{};
      if (length(n) < 0.05) { const Ball* b = air.nearest(there - u * g.depth, now); if (b) n = without(b->n, u); }
      n = length(n) < 1e-6 ? unit(side) * -1. : unit(n);
      double into = dot(side, n); if (turn == 1 || into >= 0) { side = {}; break; }
      side += n * -into;
    }
    v = side + u * dot(v, u);
  }
  vel = go(pos, v, dt, now, air) - carry;
  if (grounded && spin != 0) rot = unit(about(u, spin * dt) * rot);
}

// Something moved into us, or the world changed. Out the short way, in small steps, and never into what stands still.
void Pilot::get_out(double dt, double now, const Air& air, const Ball& in, double room) {
  trapped += dt; Vec push = in.n * (HARD + 0.02 - room); bool moves = in.kind == 4 || length(in.speed) > 0;
  if (moves && trapped >= 0.1) {  // squeezed: wait for a spot with room that touches the surface we are in
    push = {};
    for (const Ball& w : air.all()) {
      Vec way = w.centre(now) - pos; double far = length(way);
      if (std::fabs(now - w.t) < 0.1 && w.d >= HARD && far < 1 && dot(way, in.n) > 0.9 * far && w.d >= far + room - 0.03) { push = way; break; }
    }
    if (length(push) == 0) return;
  }
  if (double l = length(push), most = 5 * dt; l > most) push = push * (most / l);
  push += in.speed * dt;
  if (moves) for (const Ball& w : air.all())
    if (w.kind != 4 && w.kind != 2 && air.tells(w, pos, now) && w.height(pos + push, now) < HARD && dot(push, w.n) < 0) push = without(push, w.n);
  pos += push;
  if (!moves && trapped > 0.5 && length(safe) > 0) pos = safe, safe = vel = carry = {};
}

void Pilot::step(double dt, double now, const Air& air, const Planets& all) {
  if (dt <= 0) return;
  if (dt > 0.0101) { step(dt / 2, now - dt / 2, air, all); return step(dt / 2, now, air, all); }
  find_upright(all);
  double rate = 1.2 * fov() / WIDE * dt;
  turn(held.turn[0] * rate, held.turn[1] * rate, held.turn[2] * dt);
  zoom = std::clamp(zoom + held.zooming * 2.5 * dt, 0., MOST_ZOOM);
  Vec before = unit(pos);
  const Ball* b = air.tightest(pos, now); double room = b ? b->height(pos, now) : INFINITY;
  look_for_water(dt, now, air);
  if (room < HARD) {
    get_out(dt, now, air, *b, room);
  } else {
    trapped = 0;
    if (mode == WALK) walk(dt, now, air, all[planet].gravity); else fly(dt, now, air);
    if (b && room > SOFT && b->kind != 4) safe = pos;
  }
  keep_level(before, dt);
}

// Where to ask for the nearest surface, for answers that arrive `ahead` seconds from now.
size_t Pilot::questions(double now, double ahead, const Air& air, std::array<Vec, MOST_QUESTIONS>& out) const {
  size_t n = 0; Vec u = unit(pos), w = wish(), here = pos + (vel + carry) * ahead; double then = now + ahead;
  out[n++] = here;
  const Ball* b = air.nearest(here, then); if (const Ball* in = air.tightest(here, then); in && in->height(here, then) < HARD) b = in;
  if (!b) return n;
  double room = b->height(here, then); Vec dir = swimming && length(vel) > 0.1 ? unit(vel) : length(w) > 0 ? unit(w) : length(vel) > 0.01 ? unit(vel) : Vec{};
  bool moving = length(dir) > 0;
  if (moving) out[n++] = here + dir * std::max(0.6 * (b->kind == 2 ? air.room(here, then) : room), 0.12);
  if (room < 0.5) out[n++] = here + b->n * std::max(0.2, 0.12 - room);
  if (wet && sea == 0) out[n++] = here + u * std::exp2(std::fmod(std::floor(now * 60), 13));  // where is the surface?
  if (double high = length(here) - sea; sea > 0 && std::fabs(high) < 3 + length(vel) * 0.2) {  // the surface, and just below it, to get through
    const Ball* w = air.water(here, then, false); double under = std::clamp(0.1 * (w->bed - length(w->p) + sea), 0.02, 0.2);  // the shallower, the closer to the surface
    out[n++] = here + u * (0.5 - high); out[n++] = here - u * (under + high);
    if (moving) out[n++] = here + without(dir, u) * 0.35 - u * (under + high);
  }
  bool near_floor = mode == WALK || mode == LAND || held.move[1] < 0;
  if (!near_floor || room > 60) return n;
  bool rides = grounded && length(carry) > 0;
  double reach = TALL + STEP + std::max(0., -dot(vel, u)) * 0.3;
  for (int i = 0; i < (moving || rides ? 2 : 1); i++) {
    Vec at = i ? here + (moving ? without(dir, u) : without(rotate(rot, {1, 0, 0}), u)) * 0.35 : here; Floor f = floor_below(air, at, u, reach, then);
    double end = std::min(f.depth, reach) - 0.15;
    if (n < out.size()) out[n++] = at - u * std::max(end, 0.1);
    if (n < out.size()) out[n++] = at - u * std::max(0.3, std::min(floor, TALL) - STEP - 0.1);
  }
  return n;
}
}  // namespace play
