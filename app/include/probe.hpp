#pragma once
#include "feedback.hpp"

namespace mrzh {
inline constexpr int calibration_seconds=30;

// Relative to the confirmed send totals at user start. Missed slots are
// skipped, not queued. At most one small step and one axis per fresh tick.
class Probe {
 public:
  using Totals=std::array<long long,2>;
  static constexpr int duration_ms=calibration_seconds*1000;
  void start(Totals totals){origin_=totals;slot_=-1;}
  SentMotion::Counts step(int elapsed,Totals sent,bool pending){
    if(elapsed<600 || elapsed>=duration_ms-200 || pending)return {};
    const int slot=(elapsed-600)/36;
    if(slot<=slot_)return {};
    slot_=slot;
    constexpr int profile[]={24,48,24,0,-24,-48,-24,0,0,0};
    const int axis=(slot/10)%2;
    SentMotion::Counts move{};
    for(int a:{1-axis,axis}){
      const int target=(a==axis && elapsed<duration_ms-600)?profile[slot%10]:0;
      const auto delta=target-(sent[a]-origin_[a]);
      if(delta){move[a]=int(std::clamp(delta,-24LL,24LL));break;}
    }
    return move;
  }
 private:
  Totals origin_{};
  int slot_{-1};
};
}
