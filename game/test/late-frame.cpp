// g++ -std=c++20 -O2 -pthread -fno-access-control game/test/late-frame.cpp -lx264 -l:libjpeg.a -o /tmp/late && /tmp/late
// Run the actual dealer. Its detached timer is excluded by the dealer's mutex.
#ifdef NDEBUG
#error Enable assertions for this test
#endif
#include "../stream/deal.hpp"
#include <array>
#include <cassert>
#include <cstdlib>

int main() {
  using namespace std::chrono_literals;
  using deal::Clock;
  using deal::Dealer;
  Dealer test({});
  std::lock_guard guard(test.gate);
  std::array<Dealer::VM, 4> fleet{};
  for (auto &v : fleet) {
    v.id = v.number = unsigned(test.vms.size()) + 1;
    v.cores = 16;
    v.speed = 16;
    test.vms.push_back(&v);
  }
  auto &pilot = test.players[4];
  pilot.id = 4;
  pilot.join = std::make_shared<join::Player>(pilot.id, [](const auto &) {});
  pilot.next = [](auto &v, auto n) {
    v.w = 1920;
    v.h = 1080;
    v.state.assign(960, uint8_t(n));
    return true;
  };
  pilot.ready = {1, 2, 3, 4};
  test.start(pilot, {1}, 0);
  auto &s = test.shots.front();
  assert(s.pieces.size() == 255);
  for (auto &piece : s.pieces) piece.done = true;
  auto &tail = s.pieces.back();
  tail.done = false;
  s.fresh = s.left = 1;
  test.give(fleet[0], s, tail);
  fleet[0].line.clear();
  auto &order = fleet[0].holds.front();
  // One order was predicted to take a very long time. A delayed worker
  // is the only one with that order. Other workers are available.
  s.began = pilot.began = order.given = Clock::now() - 6s;
  tail.due = Clock::now() + 100s;
  auto costs = pilot.cost;
  test.unstick();
  if (test.shots.empty() || test.shots.front().number != 1) {
    std::fputs("Discarded a frame with 254 finished pieces\n", stderr);
    std::_Exit(2);
  }
  assert(test.shots.front().left == 1 && test.total.dropped == 0);
  assert(pilot.cost == costs && test.shots.size() == 2);
  assert(test.shots.back().number == 2 && !test.in(test.shots.back(), fleet[0]));
  pilot.began -= 6s;
  test.unstick();
  assert(test.shots.size() == 2 && test.shots.front().number == 1);
  // A refused world cannot be loaned. Keep the more complete older
  // image and use a single fresh camera to recover.
  for (auto &q : test.shots) q.barred = {2, 3, 4};
  pilot.began -= 6s;
  test.unstick();
  assert(test.shots.size() == 2 && test.shots.front().number == 1 && test.shots.back().number == 3);
  s.barred.clear();
  test.finish(std::prev(test.shots.end()));
  // No later world, no second assignment to the same worker, no third copy.
  auto &advanced = fleet[1], &free = fleet[2], &other = fleet[3];
  advanced.knows.push_back(2);
  advanced.world.assign(Dealer::world(s), 2);
  assert(!test.reaches(advanced, s));
  pilot.waits = true;
  fleet[0].heard = Clock::now();
  test.feed();
  assert(advanced.holds.empty());
  assert(tail.holders.size() == 2 && free.holds.size() == 1 && other.holds.empty());
  assert(free.holds.front().picture == s.number && free.holds.front().x == tail.x);
  test.quit(pilot.id);
  for (auto &v : fleet) {
    v.holds.clear();
    v.waiting = 0;
    v.owes = 0;
  }
  // With no frame pending, recovery must actually dispatch the latest
  // available view, respect the player's worker cap and leave a stopped
  // player stopped.
  pilot.waits = false;
  pilot.halted = true;
  pilot.began -= 6s;
  test.unstick();
  assert(test.shots.empty());
  pilot.halted = false;
  pilot.most = 1;
  pilot.team = {4};
  test.unstick();
  assert(test.shots.size() == 1 && test.shots.front().team == pilot.team);
  assert(test.shots.front().number == 4);
  pilot.next = [](auto &v, auto n) {
    v.w = 320;
    v.h = 160;
    v.state.assign(960, uint8_t(n));
    return true;
  };
  test.start(pilot, {4}, 0);
  assert(test.shots.size() == 1 && test.shots.front().number == 5);
  assert(test.shots.front().pieces.size() == pilot.cost.size());
  std::puts("Late partial frame, independent successor, world order, stop and worker cap passed");
  std::fflush(stdout);
  std::_Exit(0);
}
