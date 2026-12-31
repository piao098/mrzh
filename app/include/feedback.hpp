#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

namespace mrzh {
// Model send -> next observable motion in crop pixels, not network RTT.
// All timestamps are on the same steady clock. The sender owns synchronization.
class SentMotion {
 public:
  static constexpr float full_effect_ms = 40.f;
  static constexpr float fade_effect_ms = 20.f;
  static constexpr float x_effect_per_input = .50f;
  static constexpr float y_effect_per_input = .65f;
  using Time = std::chrono::steady_clock::time_point;
  using XY = std::array<float,2>;

  void record(Time sent, std::array<int,2> delta) {
    history_[next_] = {sent,delta};
    next_ = (next_+1)%history_.size();
    count_ = std::min(count_+1,history_.size());
  }
  void reset() { count_=next_=0; }

  XY unseen(Time ready) const {
    XY pending{};
    for (size_t i=0;i<count_;++i) {
      const auto& event=history_[(next_+history_.size()-1-i)%history_.size()];
      const float age=std::chrono::duration<float,std::milli>(ready-event.sent).count();
      if (age>=full_effect_ms+fade_effect_ms) break;
      // Full credit for the measured response delay, then retire smoothly.
      // A send after capture but before this decision also gets full credit.
      const float fraction=std::clamp((full_effect_ms+fade_effect_ms-age)/fade_effect_ms,0.f,1.f);
      pending[0]+=event.delta[0]*x_effect_per_input*fraction;
      pending[1]+=event.delta[1]*y_effect_per_input*fraction;
    }
    return pending;
  }

  static float residual(float error,float pending) {
    // Never create a reversal or enlarge a move from an estimate alone.
    const float credit=std::clamp(pending,std::min(0.f,error),std::max(0.f,error));
    return error-credit;
  }
 private:
  struct Event { Time sent; std::array<int,2> delta; };
  std::array<Event,64> history_{};
  size_t next_{},count_{};
};
}
