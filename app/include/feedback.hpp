#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

namespace mrzh {
inline constexpr unsigned long mouse_signature=0x4D525A48UL;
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
  struct Response {
    XY scale{x_effect_per_input,y_effect_per_input};
    float delay_ms{50.f}, spread_ms{20.f};
  };
  struct Budget {
    Time ready; XY error; bool close_range{};
    Response response{};
    XY hand{},follow{};
    bool sync{},first_observation{};
    Response measured{};
    XY closing{},pursuit{};
    XY approach{};
    float approach_share{},relax_closing{};
  };
  struct Sample {
    XY visible{},pending{};
    std::array<long long,2> counts{};
    Time last_send{};
    XY scale{x_effect_per_input,y_effect_per_input};
  };
  Sample sample(Time ready,Response response) const {
    Sample s{{},unseen(ready,{},response),total_};
    s.scale=response.scale;
    for(int a=0;a<2;++a)s.visible[a]=float(total_[a])*response.scale[a]-s.pending[a];
    return s;
  }

  // Use the original two-dimensional distance: neither a small residual
  // after credit nor one small axis should unlock a distant target.
  static float proximity(XY error) {
    const float t=std::clamp((56.f-std::hypot(error[0],error[1]))/36.f,0.f,1.f);
    return t*t*(3.f-2.f*t);
  }
  static constexpr float close_share=.75f;

  void record(Time sent, std::array<int,2> delta,bool physical=false) {
    for(int a=0;a<2;++a)total_[a]+=delta[a];
    // Merge high polling rate physical samples inside one millisecond.
    if(physical && count_){
      auto& prev=history_[(next_+history_.size()-1)%history_.size()];
      if(sent>=prev.sent && sent-prev.sent<std::chrono::milliseconds(1)){
        for(int a=0;a<2;++a)prev.delta[a]+=delta[a];
        return;
      }
    }
    history_[next_] = {sent,delta};
    next_ = (next_+1)%history_.size();
    count_ = std::min(count_+1,history_.size());
  }
  void reset() { count_=next_=0;total_={}; }

  XY unseen(Time ready, XY direction={}) const {return unseen(ready,direction,Response{});}
  XY unseen(Time ready, XY direction, Response response) const {
    XY pending{};
    for (size_t i=0;i<count_;++i) {
      const auto& event=history_[(next_+history_.size()-1-i)%history_.size()];
      const float age=std::chrono::duration<float,std::milli>(ready-event.sent).count();
      const float end=response.delay_ms+.5f*response.spread_ms;
      if (age>=end) break;
      // Full credit for the measured response delay, then retire smoothly.
      // A send after capture but before this decision also gets full credit.
      const float fraction=std::clamp((end-age)/response.spread_ms,0.f,1.f);
      for (int a=0;a<2;++a) {
        if (direction[a]*event.delta[a]<0) continue;
        pending[a]+=event.delta[a]*response.scale[a]*fraction;
      }
    }
    return pending;
  }

  // Final cap in input counts. Keep opposite sends from refunding a burst.
  // The controller already applied residual correction: intersect its request
  // with available room, don't subtract the same credit from that request.
  Counts limit(Budget budget, Counts request) const {
    // Reserve part of a large first correction for the next observation.
    const float far_share=budget.first_observation ? .35f : .50f;
    const float share=budget.close_range ? far_share+(close_share-far_share)*proximity(budget.error) : .50f;
    const auto used=unseen(budget.ready,budget.error,budget.response);
    const auto observed=budget.sync ? unseen(budget.ready,budget.error,budget.measured) : used;
    const auto opposite=unseen(budget.ready,{-budget.error[0],-budget.error[1]},budget.response);
    for(int a=0;a<2;++a){
      // Ignore only a tiny counterstep while the opposite move is still
      // arriving. A sustained small offset can be corrected after it expires.
      // In sync mode a small counterstep must outlast most of
      // the previous send's response. Large turns are never held here.
      const float magnitude=std::abs(budget.error[a]);
      if(budget.sync && magnitude<48.f && opposite[a]!=0.f){
        const float wait=std::min(56.f,budget.response.delay_ms)*std::clamp((48.f-magnitude)/24.f,0.f,1.f);
        for(size_t i=0;i<count_;++i){
          const auto& event=history_[(next_+history_.size()-1-i)%history_.size()];
          if(std::chrono::duration<float,std::milli>(budget.ready-event.sent).count()>=wait)break;
          if(event.delta[a]*budget.error[a]<0){request[a]=0;break;}
        }
      }
      if(magnitude<=4.f && opposite[a]!=0.f){
        request[a]=0;
        continue;
      }
      const float guard=budget.sync && !budget.first_observation ?
        budget.closing[a]*(1.f-budget.approach[a]*budget.relax_closing) : 1.f;
      const float effect=std::lerp(budget.measured.scale[a],budget.response.scale[a],guard);
      const float reserved=std::lerp(std::abs(observed[a]),std::abs(used[a]),guard);
      const float follow=budget.follow[a]*budget.error[a]>0 ?
        std::min(std::abs(budget.follow[a]),std::abs(budget.error[a])):0.f;
      const float normal_share=std::lerp(share,std::max(share,.65f),budget.pursuit[a]);
      const float position_share=std::lerp(normal_share,budget.approach_share,budget.approach[a]);
      const float allowance=std::max(effect,follow+position_share*(magnitude-follow));
      const float room=std::max(0.f,allowance-reserved-(budget.hand[a]*budget.error[a]>0?std::abs(budget.hand[a]):0.f));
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
  std::array<long long,2> total_{};
  std::array<Event,256> history_{};
  size_t next_{},count_{};
};
}
