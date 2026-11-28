#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace weasel {
// PBGRA blending: one reusable output buffer; no allocation or alpha-over.
inline void BlendSleepyPixels(const uint8_t* a,
                              const uint8_t* b,
                              uint8_t* out,
                              size_t bytes,
                              uint8_t mix) {
  for (size_t i = 0; i < bytes; ++i)
    out[i] =
        static_cast<uint8_t>((a[i] * (255 - mix) + b[i] * mix + 127) / 255);
}
inline bool SleepyAlphaHit(const uint8_t* pixels,
                           size_t width,
                           size_t height,
                           float x,
                           float y) {
  if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 || x >= width ||
      y >= height)
    return false;
  return pixels[(static_cast<size_t>(y) * width + static_cast<size_t>(x)) * 4 +
                3] >= 128;
}
struct SleepyCatPose {
  uint8_t from = 0, to = 0, mix = 0;
  float breathing = 1;
};

// UI-thread state only. All times are monotonic milliseconds; no tick replay.
class SleepyCatAnimation {
 public:
  void Start(uint64_t now) {
    if (running_)
      return;
    running_ = true;
    idleStart_ = now;
    dwelling_ = false;
  }
  void Stop(uint64_t now) {
    if (stretching_)
      cooldownUntil_ = now + 10000;
    running_ = stretching_ = dwelling_ = false;
  }
  bool Stretching() const { return stretching_; }
  void Tick(uint64_t now, bool overCat, bool cursorMoved = true) {
    if (!running_)
      return;
    if (!overCat) {
      if (cursorMoved)
        needsExit_ = false;
      dwelling_ = false;
    }
    if (stretching_) {
      if (now - stretchStart_ >= 2500) {
        stretching_ = false;
        cooldownUntil_ = stretchStart_ + 2500 + 10000;
        idleStart_ = stretchStart_ + 2500;
        dwelling_ = false;
      }
      return;
    }
    if (!overCat || needsExit_ || now < cooldownUntil_) {
      dwelling_ = false;
      return;
    }
    if (!dwelling_) {
      dwelling_ = true;
      dwellStart_ = now;
    }
    if (now - dwellStart_ >= 1000) {
      stretchBreathing_ = Pose(now).breathing;
      stretching_ = true;
      stretchStart_ = now;
      needsExit_ = true;
      dwelling_ = false;
    }
  }
  SleepyCatPose Pose(uint64_t now) const {
    SleepyCatPose pose;
    if (!running_)
      return pose;
    if (!stretching_) {
      const double phase =
          static_cast<double>((now - idleStart_) % 4000) / 4000;
      const double wave = std::sin(3.14159265358979323846 * phase);
      pose.breathing = 1 + static_cast<float>(0.012 * wave * wave);
      return pose;
    }
    const uint64_t elapsed = now - stretchStart_;
    // Ease the current breath back to baseline during the first crossfade.
    if (elapsed < 220) {
      const double t = static_cast<double>(elapsed) / 220;
      pose.breathing = 1 + (stretchBreathing_ - 1) *
                               static_cast<float>(1 - t * t * (3 - 2 * t));
    }
    struct Transition {
      uint64_t start, end;
      uint8_t from, to;
    };
    static constexpr Transition transitions[] = {{0, 220, 0, 1},
                                                 {650, 850, 1, 2},
                                                 {1250, 1480, 2, 3},
                                                 {2050, 2500, 3, 0}};
    uint8_t current = 0;
    for (const auto& transition : transitions) {
      if (elapsed < transition.start)
        break;
      if (elapsed < transition.end) {
        const double t = static_cast<double>(elapsed - transition.start) /
                         (transition.end - transition.start);
        pose.from = transition.from;
        pose.to = transition.to;
        pose.mix = static_cast<uint8_t>(std::lround(255 * t * t * (3 - 2 * t)));
        return pose;
      }
      current = transition.to;
    }
    pose.from = pose.to = current;
    return pose;
  }

 private:
  bool running_ = false, stretching_ = false, dwelling_ = false;
  bool needsExit_ = false;
  float stretchBreathing_ = 1;
  uint64_t idleStart_ = 0, dwellStart_ = 0, stretchStart_ = 0;
  uint64_t cooldownUntil_ = 0;
};
}  // namespace weasel
