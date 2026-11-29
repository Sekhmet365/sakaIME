#include "../WeaselUI/SleepyCatAnimation.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <array>
using namespace weasel;

int main() {
  SleepyCatAnimation a;
  a.Start(0);
  a.Tick(0, true);
  a.Tick(999, true);
  assert(!a.Stretching());
  a.Tick(1000, false);
  a.Tick(1001, true);
  a.Tick(2000, true);
  assert(!a.Stretching());
  a.Tick(2001, true);
  assert(a.Stretching());
  auto pose = a.Pose(2111);
  assert(pose.from == 0 && pose.to == 1 && pose.mix == 128);
  a.Start(2200);  // Candidate updates must not restart an active controller.
  assert(a.Stretching());
  a.Tick(2201, false);
  assert(a.Stretching());
  a.Tick(6000, true);
  assert(a.Stretching());
  a.Tick(6001, true);
  assert(!a.Stretching());
  pose = a.Pose(6001);
  assert(pose.from == 0 && pose.to == 0 && pose.breathing == 1);
  a.Tick(16000, true);
  assert(!a.Stretching());
  a.Tick(16001, true);
  assert(!a.Stretching());
  a.Tick(17000, true);
  assert(!a.Stretching());
  a.Tick(17001, true);
  assert(a.Stretching());  // Exit was observed during stretch.

  static_assert(
      SleepyCatTiming::enter == 800 && SleepyCatTiming::hold == 2000 &&
      SleepyCatTiming::returning == 800 && SleepyCatTiming::settle == 400);
  static_assert(SleepyCatTiming::duration == 4000);
  SleepyCatAnimation phases;
  phases.Start(0);
  phases.Tick(0, true);
  phases.Tick(1000, true);
  // Sample every millisecond of full stretch and settling: no lingering blends.
  for (uint64_t elapsed = 800; elapsed < 2800; ++elapsed) {
    const auto hold = phases.Pose(1000 + elapsed);
    assert(hold.from == 2 && hold.to == 2 && hold.mix == 0 &&
           hold.breathing == 1);
  }
  pose = phases.Pose(1700);
  assert(pose.from == 1 && pose.to == 2 && pose.mix == 128);
  pose = phases.Pose(3900);
  assert(pose.from == 2 && pose.to == 3 && pose.mix == 128);
  pose = phases.Pose(4500);
  assert(pose.from == 3 && pose.to == 0 && pose.mix == 128);
  for (uint64_t elapsed = 3600; elapsed < 4000; ++elapsed) {
    const auto settle = phases.Pose(1000 + elapsed);
    assert(settle.from == 0 && settle.to == 0 && settle.mix == 0 &&
           settle.breathing == 1);
  }
  phases.Tick(4999, true);
  assert(phases.Stretching());
  phases.Tick(5000, true);
  assert(!phases.Stretching() && phases.Pose(5000).breathing == 1);
  // The 10-second cooldown starts after settling, not after the return fade.
  phases.Tick(5001, false);
  phases.Tick(14000, true);
  phases.Tick(14999, true);
  assert(!phases.Stretching());
  phases.Tick(15000, true);
  phases.Tick(15999, true);
  assert(!phases.Stretching());
  phases.Tick(16000, true);
  assert(phases.Stretching());

  SleepyCatAnimation held;
  held.Start(0);
  held.Tick(0, true);
  held.Tick(1000, true);
  held.Tick(5000, true);
  held.Tick(30000, true);
  assert(!held.Stretching());  // Stationary hover never retriggers.
  held.Tick(30001, false);
  held.Tick(30002, true);
  held.Tick(31001, true);
  assert(!held.Stretching());
  held.Tick(31002, true);
  assert(held.Stretching());

  SleepyCatAnimation breathToStretch;
  breathToStretch.Start(0);
  breathToStretch.Tick(1000, true);
  const float beforeStretch = breathToStretch.Pose(2000).breathing;
  breathToStretch.Tick(2000, true);
  assert(breathToStretch.Stretching());
  assert(breathToStretch.Pose(2000).breathing == beforeStretch);
  assert(breathToStretch.Pose(2220).breathing == 1);

  SleepyCatAnimation edge;
  edge.Start(0);
  edge.Tick(0, true, false);
  edge.Tick(1000, true, false);
  assert(edge.Stretching());
  edge.Tick(2000, false, false);  // Shape/occlusion moved, not the pointer.
  edge.Tick(5000, true, false);
  edge.Tick(30000, true, false);
  assert(!edge.Stretching());
  edge.Tick(31000, false, true);
  edge.Tick(31001, true, true);
  edge.Tick(32001, true, false);
  assert(edge.Stretching());

  SleepyCatAnimation delayed;
  delayed.Start(0);
  delayed.Tick(0, true);
  delayed.Tick(1000, true);
  pose = delayed.Pose(3900);
  assert(pose.from == 2 && pose.to == 3 && pose.mix > 0);
  delayed.Tick(50000, false);
  assert(!delayed.Stretching());
  assert(delayed.Pose(50000).from == 0);
  delayed.Tick(50001, true);
  delayed.Tick(51001, true);
  assert(delayed.Stretching());  // Cooldown uses logical completion, not
                                 // delayed tick.

  SleepyCatAnimation hidden;
  hidden.Start(0);
  hidden.Tick(0, true);
  hidden.Tick(1000, true);
  hidden.Stop(1200);
  assert(!hidden.Stretching() && hidden.Pose(1200).breathing == 1);
  hidden.Start(1300);
  hidden.Tick(1300, false);
  hidden.Tick(1400, true);
  hidden.Tick(11199, true);
  assert(!hidden.Stretching());
  hidden.Tick(11200, true);
  hidden.Tick(12199, true);
  assert(!hidden.Stretching());
  hidden.Tick(12200, true);
  assert(hidden.Stretching());

  SleepyCatAnimation breathing;
  breathing.Start(100);
  assert(breathing.Pose(100).breathing == 1);
  assert(std::abs(breathing.Pose(2100).breathing - 1.035f) < 0.000001f);
  assert(breathing.Pose(4100).breathing == 1);
  for (uint64_t t = 100; t < 20100; t += 33) {
    const float b = breathing.Pose(t).breathing;
    assert(b >= 1 && b <= 1.035001f);
  }

  const uint8_t pixels[] = {0,  0,  0,  0,   10, 20, 30, 127,
                            10, 20, 30, 128, 10, 20, 30, 255};
  assert(!SleepyAlphaHit(pixels, 2, 2, 0, 0));
  assert(!SleepyAlphaHit(pixels, 2, 2, 1, 0));
  assert(SleepyAlphaHit(pixels, 2, 2, 0, 1));
  assert(SleepyAlphaHit(pixels, 2, 2, 1.9f, 1.9f));
  assert(!SleepyAlphaHit(pixels, 2, 2, -0.1f, 0));
  assert(!SleepyAlphaHit(pixels, 2, 2, 2, 1));
  assert(!SleepyAlphaHit(pixels, 2, 2, 0,
                         std::numeric_limits<float>::quiet_NaN()));
  const std::array<uint8_t, 8> first{{0, 0, 0, 0, 4, 40, 80, 100}};
  const std::array<uint8_t, 8> last{{80, 90, 100, 128, 120, 220, 250, 255}};
  std::array<uint8_t, 8> out{};
  for (unsigned mix = 0; mix <= 255; ++mix) {
    BlendSleepyPixels(first.data(), last.data(), out.data(), out.size(),
                      static_cast<uint8_t>(mix));
    for (size_t p = 0; p < out.size(); p += 4)
      for (size_t c = 0; c < 3; ++c)
        assert(out[p + c] <= out[p + 3]);
    if (mix == 0)
      assert(out == first);
    if (mix == 255)
      assert(out == last);
  }
  std::cout
      << "PASS: timing, lifecycle, breathing, alpha hit and PBGRA blending"
      << std::endl;
}
