#pragma once
#include <chrono>

namespace timer {
class Countdown {
 public:
  using Clock = std::chrono::steady_clock;
  explicit Countdown(std::chrono::milliseconds duration) : duration_(duration) {}

  // A key held across startup or expiry must be released before a new cast.
  int update(Clock::time_point now, bool down) {
    const bool pressed = down && !was_down_;
    was_down_ = down;
    if (pressed && now >= end_) end_ = now + duration_;
    if (now >= end_) return 0;
    return static_cast<int>(std::chrono::ceil<std::chrono::seconds>(end_ - now).count());
  }

 private:
  bool was_down_{true};
  Clock::time_point end_{Clock::time_point::min()};
  std::chrono::milliseconds duration_;
};
}
