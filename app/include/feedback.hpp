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
  using Counts = std::array<int,2>;
  struct Budget { Time ready; XY error; bool close_range{}; };

  // Use the original two-dimensional distance: neither a small residual
  // after credit nor one small axis should unlock a distant target.
  static float proximity(XY error) {
    const float t=std::clamp((56.f-std::hypot(error[0],error[1]))/36.f,0.f,1.f);
    return t*t*(3.f-2.f*t);
  }
  static constexpr float close_share=.75f;

  void record(Time sent, std::array<int,2> delta) {
    history_[next_] = {sent,delta};
    next_ = (next_+1)%history_.size();
    count_ = std::min(count_+1,history_.size());
  }
  void reset() { count_=next_=0; }

  XY unseen(Time ready, XY direction={}) const {
    XY pending{};
    for (size_t i=0;i<count_;++i) {
      const auto& event=history_[(next_+history_.size()-1-i)%history_.size()];
      const float age=std::chrono::duration<float,std::milli>(ready-event.sent).count();
      if (age>=full_effect_ms+fade_effect_ms) break;
      // Full credit for the measured response delay, then retire smoothly.
      // A send after capture but before this decision also gets full credit.
      const float fraction=std::clamp((full_effect_ms+fade_effect_ms-age)/fade_effect_ms,0.f,1.f);
      for (int a=0;a<2;++a) {
        if (direction[a]*event.delta[a]<0) continue;
        pending[a]+=event.delta[a]*(a==0?x_effect_per_input:y_effect_per_input)*fraction;
      }
    }
    return pending;
  }

  // Final cap in input counts. Keep opposite sends from refunding a burst.
  // The controller already applied residual correction: intersect its request
  // with available room, don't subtract the same credit from that request.
  Counts limit(Budget budget, Counts request) const {
    const float share=budget.close_range ? .50f+(close_share-.50f)*proximity(budget.error) : .50f;
    const auto used=unseen(budget.ready,budget.error);
    const auto opposite=unseen(budget.ready,{-budget.error[0],-budget.error[1]});
    for(int a=0;a<2;++a){
      // Ignore only a tiny counterstep while the opposite move is still
      // arriving. A sustained small offset can be corrected after it expires.
      if(std::abs(budget.error[a])<=4.f && opposite[a]!=0.f){
        request[a]=0;
        continue;
      }
      const float effect=a==0?x_effect_per_input:y_effect_per_input;
      const float allowance=std::max(effect,share*std::abs(budget.error[a]));
      const float room=std::max(0.f,allowance-std::abs(used[a]));
      const int cap=static_cast<int>(std::floor(room/effect+1e-5f));
      request[a]=request[a]*budget.error[a]>0 ? std::clamp(request[a],-cap,cap) : 0;
    }
    return request;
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
