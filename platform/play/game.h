// The game: players, clock, places, flights. No network code and no threads: the caller makes all calls from one thread.
//
//   Game game(load_planets("play/planets.json"), load_places("play/places.json"), game_time_now);
//   uint32_t me = game.join(identity, now);         // the same identity comes back to where it was
//   loop:  game.input(me, intent, now);             // as soon as it arrives
//          game.advance(now);                       // about 120 times a second
//          n = game.asks(now, questions);           // right after: send to the surface socket, at most 64 per packet
//          game.answers(replies, now);              // as soon as they arrive, in any order
//          game.camera(me, now, camera);            // whenever a picture can start. Includes every input so far
//
// `now` is CLOCK_MONOTONIC in nanoseconds. Places in space are metres from a planet's centre in the frame that turns
// with the planet: +Z is north, the ground never moves. See planets.json.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "../../contracts/frame.h"

// One message from the player's page. 56 bytes, little endian, written by platform/web/input.js. Mouse, keyboard, touch and
// gamepad all end up here. "Held" values stay until the next message. "Since" values are what happened since the last one.
typedef struct {
  uint32_t number;   // rises by 1
  uint32_t buttons;  // held: CPUW_FAST ...
  double at;         // the page's clock in seconds
  float move[3];     // held: right, up, forward, each -1 to 1
  float turn[3];     // held: right, up, roll right, each -1 to 1
  float look[2];     // since: right, up. 1 turns by one height of the picture, at any zoom
  float zoom;        // since: doublings, positive is closer
  float zooming;     // held: -1 to 1
} CpuwIntent;
enum { CPUW_FAST = 1, CPUW_SLOW = 2, CPUW_LAND = 4 };  // LAND: go down to the ground and walk, or take off again

namespace play {
struct Vec { double x = 0, y = 0, z = 0; };
struct Quat { double x = 0, y = 0, z = 0, w = 1; };

struct Planet {
  std::string name;
  double radius, top;               // metres. Nothing solid that belongs to the ground is higher than radius + top
  double density, gravity;          // kg/m3, and m/s2 at the surface, which follows from it
  double turn;                      // seconds for one turn against the stars
  double tilt, lean;                // radians: axis against the orbit's normal, and the direction it leans to
  int around;                       // planet number, or -1 for the star
  double orbit, year, incline, node, phase;  // metres, seconds (follows from the masses), radians. Orbits are circles
};
struct Star { double mass, radius, power; };  // kg, metres, watts. It stands still at the origin
struct Frame { Vec centre, speed, spin; Quat rot; };  // from the planet's turning frame to the star's frame

struct Planets : std::vector<Planet> {
  Star star;
  Frame frame(int planet, double time) const;
  Vec sun(int planet, double time) const;                     // unit, towards the star, in the planet's turning frame
  Vec between(int from, int to, double time) const;           // from one centre to the other, in the star's axes, exact for moons
  double hour(int planet, double lon, double time) const;     // time of day, 0 to 24, noon is 12
};
Planets load_planets(const std::string& path);

double shared_time();  // seconds since 1 January 2026 UTC on this machine's clock: the game time to start with

struct Place { std::string id, name; int planet; double lat, lon, height, heading, pitch, zoom, hour; };  // see README
std::vector<Place> load_places(const std::string& path);

// Asks for nearest surfaces and waits for the answers. For offline use: settling a flight, tests.
using Surface = std::function<void(std::span<const CpuwAsk>, std::span<CpuwAnswer>)>;
void smooth(const Planets&, std::span<const CpuwAsk>, std::span<CpuwAnswer>);  // bare spheres, for a stand-in engine

struct View { int planet; Vec pos; Quat rot; double zoom, fov_y, time; };

// A fixed route. The file gives heights above the ground, so it is settled against the world once. After that it is a
// pure function of time, the same on every machine.
class Flight {
 public:
  std::string id, name;
  double seconds, start;  // length, and the game time at which it begins
  View at(double t) const;
  void settle(const Planets&, const Surface&);
  struct Key { double t, lat, lon, height, heading, pitch, zoom; bool target; double at_lat, at_lon, at_height, at_ground; int at_planet; };
  int planet;
  std::vector<Key> keys;
  std::vector<double> ground;  // metres above the radius, every 1/8 s
  Planets planets;
};
Flight load_flight(const std::string& path, const Planets&);

struct Mover { CpuwMover body; float spin[3]; float radius; int planet; };  // spin: radians per second. radius: a ball around all of it
// Kinds and flags for the players that a camera lists. Surface answers must leave out movers with CPUW_NOT_SOLID.
enum { CPUW_PERSON = 1, CPUW_SHIP = 2, CPUW_NOT_SOLID = 1 };
struct Body { uint32_t planet, pad; CpuwMover body; };  // one player in a snapshot

struct Status {
  bool walking, landing, swimming, arriving, flying_route;
  int planet;
  double height, speed, zoom, distance;  // metres above the ground's radius, m/s, times, metres to the nearest surface
  double answer_delay;                   // seconds
};

class Game {
 public:
  Game(Planets, std::vector<Place>, double time);
  ~Game();
  uint32_t join(std::string_view identity, uint64_t now);  // never 0. A second connection takes over from the first
  void leave(uint32_t player);                             // stops and disappears, keeps its place
  void input(uint32_t player, const CpuwIntent&, uint64_t now);
  bool go(uint32_t player, std::string_view place);        // looks for the ground first; the view changes once it is found
  void fly(uint32_t player, const Flight&, uint64_t now);  // any input takes the controls back
  void movers(std::vector<Mover>, uint64_t now);           // everything that moves and is not a player, where it is now

  void advance(uint64_t now);
  size_t asks(uint64_t now, std::span<CpuwAsk>);
  void answers(std::span<const CpuwAnswer>, uint64_t now);
  // Sets planet, input_ns, time, pos, rot, fov_y and movers. The rest is the caller's. False if there is no such player.
  bool camera(uint32_t player, uint64_t now, CpuwCamera&) const;

  double time(uint64_t now) const;           // the one clock. Other VMs take it from the camera or the snapshot
  void clock(double time, double rate, uint64_t now);  // rate 1 is real time
  Status status(uint32_t player) const;
  std::vector<Body> snapshot() const;        // everyone who is here, 72 bytes each
  std::string save() const;                  // everyone who ever joined. Private: holds identities
  void restore(const std::string&);
  const std::vector<Place>& places() const;
  const Planets& planets() const;

 private:
  struct State;
  std::unique_ptr<State> s;
};
}  // namespace play
