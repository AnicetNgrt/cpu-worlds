// g++ -std=c++20 -O2 -pthread -fno-access-control game/test/lending.cpp -o /tmp/lending && /tmp/lending
// Runs the real dealer. Its detached timer is excluded by the dealer's own mutex.
#ifdef NDEBUG
#error Enable assertions for this test
#endif
#include "../stream/deal.hpp"
#include <cassert>
#include <cstdlib>

int main() {
  using deal::Clock;
  using deal::Dealer;
  using namespace std::chrono_literals;
  Dealer test({});
  std::lock_guard guard(test.gate);
  auto &pilot = test.players[4];
  pilot.id = 4;
  pilot.ready = {1, 2, 3};
  pilot.cost.assign(255, .01);
  auto &s = test.shots.emplace_back();
  s.player = 4;
  s.number = 1;
  s.view.w = 1920;
  s.view.h = 1080;
  s.view.state.resize(960);
  std::array<Dealer::VM, 3> fleet{};
  for (unsigned i = 0; i < fleet.size(); ++i) {
    auto &m = fleet[i];
    m.id = m.number = i + 1;
    m.cores = 16;
    m.speed = 16;
    m.way = .005;
    m.holds.push_back({1, 4, 0, 0, false, .01, Clock::now(), .01});
    test.vms.push_back(&m);
  }
  for (unsigned i = 0; i < 255; ++i) {
    auto &piece = s.pieces.emplace_back();
    piece.x = uint16_t(i % 15 * 128);
    piece.y = uint16_t(i / 15 * 64);
    piece.w = 128;
    piece.h = std::min(1080 - piece.y, 64);
    piece.done = true;
    piece.run = i / 85 + 1;
    s.rank.push_back(i);
  }
  auto &idle = fleet.front();
  auto &owner = fleet.back();
  auto current = [&] {
    s.began = Clock::now();
    for (auto &m : fleet) m.heard = s.began;
  };
  // The original run of the first worker ends at index 84. A column has 17 pieces.
  auto &close = s.pieces[101];
  auto &beyond = s.pieces[102];
  auto &far = s.pieces[200];
  current();
  close.done = beyond.done = far.done = false;
  assert(test.fresh(idle, s) == &close);
  close.done = true;
  assert(!test.fresh(idle, s));
  beyond.done = true;
  // Once another picture starts, the old one must be available to any
  // idle worker. It may never again see this earlier world after changing.
  auto &next = test.shots.emplace_back();
  next.player = 4;
  next.number = 2;
  next.view.state.resize(960);
  next.view.state[0] = 1;
  s.fresh = 0;
  assert(test.shot(idle) == nullptr);
  s.fresh = 1;
  assert(test.shot(idle) == &s);
  assert(test.fresh(idle, s) == &far);
  test.shots.pop_back();
  s.fresh = 0;
  assert(!test.fresh(idle, s));
  // A quiet worker loses its reservation even before the normal stall timer.
  owner.heard = Clock::now() - 90ms;
  assert(test.fresh(idle, s) == &far);
  current();
  owner.lost = true;
  assert(test.fresh(idle, s) == &far);
  owner.lost = false;
  s.barred.push_back(owner.id);
  assert(test.fresh(idle, s) == &far);
  s.barred.clear();
  owner.holds.front().picture = 2;
  assert(test.fresh(idle, s) == &far);
  owner.holds.front().picture = s.number;
  test.players[8].id = 8;
  assert(test.fresh(idle, s) == &far);
  test.players.erase(8);
  current();
  assert(!test.fresh(idle, s));
  s.began -= 2s;
  assert(test.fresh(idle, s) == &far);
  // A late piece on a responsive owner becomes eligible for actual rescue on silence.
  current();
  far.holders = {owner.id};
  far.due = Clock::now() - 35ms;
  assert(!test.again(idle, true, false));
  owner.heard -= 90ms;
  assert(test.again(idle, true, false));
  assert(far.holders.size() == 2 && far.holders.back() == idle.id);
  std::puts("Angular edge, owner health, fallback, second pilot and duplicate rescue passed");
  std::fflush(stdout);
  // Dealer has process lifetime. Keep its detached timer locked through process exit.
  std::_Exit(0);
}
