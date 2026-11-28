#pragma once
#include <array>
#include <cstdint>
#include <random>
#include <mutex>

namespace weasel {
enum class EyeState { Closed, HalfOpen, Open };

struct TipsyEyeTiming {
  uint32_t restMin = 4000, restMax = 8000;
  uint32_t alertMin = 3000, alertMax = 6000;
  uint32_t blinkMin = 2500, blinkMax = 5000;
  uint32_t halfTransition = 66;
  uint32_t closedHold = 66;
  uint32_t staggerMin = 33, staggerMax = 99;
};
inline const TipsyEyeTiming& EyeTiming() {
  static const TipsyEyeTiming timing;
  return timing;
}

// Deadline-driven, independent of painting, layout and the Windows clock.
class TipsyEyeAnimation {
 public:
  explicit TipsyEyeAnimation(uint32_t seed = std::random_device{}())
      : random_(seed) {}
  EyeState Fox() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return eyes_[0].state;
  }
  EyeState Dog() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return eyes_[1].state;
  }
  bool Running() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_;
  }
  void Stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    StopUnlocked();
  }
  void Start(uint64_t now) {
    std::lock_guard<std::mutex> lock(mutex_);
    StopUnlocked();
    running_ = true;
    deadline_ = now + Range(EyeTiming().restMin, EyeTiming().restMax);
  }
  bool Tick(uint64_t now) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!running_)
      return false;
    const auto before =
        std::array<EyeState, 2>{{eyes_[0].state, eyes_[1].state}};
    const auto& t = EyeTiming();
    if (mode_ == Mode::Rest) {
      if (now >= deadline_)
        BeginTransition(now, Mode::Opening);
    } else if (mode_ == Mode::Opening || mode_ == Mode::Closing) {
      for (auto& eye : eyes_) {
        if (now < eye.deadline)
          continue;
        if (eye.phase == Phase::Waiting) {
          eye.state = EyeState::HalfOpen;
          eye.phase = Phase::Transition;
          eye.deadline = now + t.halfTransition;
        } else if (eye.phase == Phase::Transition) {
          eye.state =
              mode_ == Mode::Opening ? EyeState::Open : EyeState::Closed;
          eye.phase = Phase::Stable;
          eye.nextBlink = now + Range(t.blinkMin, t.blinkMax);
        }
      }
      if (eyes_[0].phase == Phase::Stable && eyes_[1].phase == Phase::Stable) {
        mode_ = mode_ == Mode::Opening ? Mode::Alert : Mode::Rest;
        deadline_ = now + (mode_ == Mode::Alert ? Range(t.alertMin, t.alertMax)
                                                : Range(t.restMin, t.restMax));
      }
    } else {
      for (auto& eye : eyes_) {
        if (eye.phase == Phase::Stable) {
          if (now < deadline_ && now >= eye.nextBlink) {
            eye.state = EyeState::HalfOpen;
            eye.phase = Phase::BlinkDown;
            eye.deadline = now + t.halfTransition;
          }
        } else if (now >= eye.deadline) {
          if (eye.phase == Phase::BlinkDown) {
            eye.state = EyeState::Closed;
            eye.phase = Phase::BlinkClosed;
            eye.deadline = now + t.closedHold;
          } else if (eye.phase == Phase::BlinkClosed) {
            eye.state = EyeState::HalfOpen;
            eye.phase = Phase::BlinkUp;
            eye.deadline = now + t.halfTransition;
          } else {
            eye.state = EyeState::Open;
            eye.phase = Phase::Stable;
            eye.nextBlink = now + Range(t.blinkMin, t.blinkMax);
          }
        }
      }
      // Finish an active blink before resting; never replay missed ticks.
      if (now >= deadline_ && eyes_[0].phase == Phase::Stable &&
          eyes_[1].phase == Phase::Stable)
        BeginTransition(now, Mode::Closing);
    }
    return before[0] != eyes_[0].state || before[1] != eyes_[1].state;
  }

 private:
  void StopUnlocked() {
    running_ = false;
    mode_ = Mode::Rest;
    eyes_ = {};
    deadline_ = 0;
  }
  enum class Mode { Rest, Opening, Alert, Closing };
  enum class Phase {
    Stable,
    Waiting,
    Transition,
    BlinkDown,
    BlinkClosed,
    BlinkUp
  };
  struct Eye {
    EyeState state = EyeState::Closed;
    Phase phase = Phase::Stable;
    uint64_t deadline = 0, nextBlink = 0;
  };
  uint32_t Range(uint32_t minimum, uint32_t maximum) {
    return std::uniform_int_distribution<uint32_t>(minimum, maximum)(random_);
  }
  void BeginTransition(uint64_t now, Mode mode) {
    mode_ = mode;
    const auto& t = EyeTiming();
    const auto lead = Range(0, 1);
    for (auto& eye : eyes_) {
      eye.phase = Phase::Waiting;
      eye.deadline = now + Range(t.staggerMin, t.staggerMax);
    }
    eyes_[lead].phase = Phase::Transition;
    eyes_[lead].state = EyeState::HalfOpen;
    eyes_[lead].deadline = now + t.halfTransition;
  }
  mutable std::mutex mutex_;
  std::mt19937 random_;
  std::array<Eye, 2> eyes_{};
  Mode mode_ = Mode::Rest;
  uint64_t deadline_ = 0;
  bool running_ = false;
};
}  // namespace weasel
