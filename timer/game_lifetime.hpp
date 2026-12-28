#pragma once
#include <chrono>
#include <windows.h>

namespace timer {
class GameLifetime {
 public:
  using Clock = std::chrono::steady_clock;
  using TimePoint = Clock::time_point;

  void request_tracking(TimePoint now) {
    tracking_ = true;
    started_ = now;
    next_discovery_ = now;
  }

  bool needs_discovery(TimePoint now) {
    if (!tracking_ || process_ || now < next_discovery_) return false;
    next_discovery_ = now + std::chrono::milliseconds(250);
    return true;
  }

  void attach(HANDLE process) { if (process) process_ = process; }

  bool should_exit(TimePoint now) const {
    if (!tracking_) return false;
    if (process_) return WaitForSingleObject(process_, 0) == WAIT_OBJECT_0;
    return now - started_ >= std::chrono::minutes(2);
  }

 private:
  bool tracking_{};
  HANDLE process_{};
  TimePoint started_{};
  TimePoint next_discovery_{};
};
}
