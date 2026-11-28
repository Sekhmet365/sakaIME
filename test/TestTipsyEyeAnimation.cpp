#include "../WeaselUI/TipsyEyeAnimation.h"
#include <cassert>
#include <iostream>

using namespace weasel;

int main() {
  const auto& timing = EyeTiming();
  assert(2 * timing.halfTransition + timing.closedHold >= 150);
  assert(2 * timing.halfTransition + timing.closedHold <= 220);
  bool independent = false;
  unsigned blinks = 0;
  for (uint32_t seed = 0; seed < 500; ++seed) {
    TipsyEyeAnimation animation(seed);
    animation.Start(0);
    assert(animation.Fox() == EyeState::Closed &&
           animation.Dog() == EyeState::Closed);
    uint64_t firstChange = 0;
    std::array<EyeState, 2> previous{{EyeState::Closed, EyeState::Closed}};
    std::array<uint64_t, 2> blinkStart{{0, 0}};
    for (uint64_t now = 0; now < 240000; now += 33) {
      const auto before =
          std::array<EyeState, 2>{{animation.Fox(), animation.Dog()}};
      const bool changed = animation.Tick(now);
      const auto states =
          std::array<EyeState, 2>{{animation.Fox(), animation.Dog()}};
      assert(changed == (before != states));
      if (changed && firstChange == 0)
        firstChange = now;
      if ((states[0] == EyeState::Closed && states[1] == EyeState::Open) ||
          (states[1] == EyeState::Closed && states[0] == EyeState::Open))
        independent = true;
      for (size_t eye = 0; eye < 2; ++eye) {
        if (previous[eye] == EyeState::Open &&
            states[eye] == EyeState::HalfOpen)
          blinkStart[eye] = now;
        if (states[eye] == EyeState::Open &&
            previous[eye] == EyeState::HalfOpen && blinkStart[eye] != 0) {
          const uint64_t elapsed = now - blinkStart[eye];
          if (elapsed < 1000) {
            assert(elapsed >= 150 && elapsed <= 220);
            ++blinks;
          }
          blinkStart[eye] = 0;
        }
      }
      previous = states;
      // A repeated timestamp must not create another displayed state.
      assert(!animation.Tick(now));
    }
    assert(firstChange >= timing.restMin && firstChange <= timing.restMax + 33);
    animation.Stop();
    assert(!animation.Running());
    assert(animation.Fox() == EyeState::Closed &&
           animation.Dog() == EyeState::Closed);
    assert(!animation.Tick(1000000));
    animation.Start(1000000);
    assert(!animation.Tick(1000000 + timing.restMin - 1));
  }
  assert(independent && blinks > 100);
  TipsyEyeAnimation delayed(7);
  delayed.Start(0);
  assert(delayed.Tick(1000000));
  assert(delayed.Fox() != EyeState::Open && delayed.Dog() != EyeState::Open);
  std::cout
      << "PASS: 500 seeded traces, " << blinks
      << " bounded blinks, independent eyes, stop/restart, delayed tick\n";
}
