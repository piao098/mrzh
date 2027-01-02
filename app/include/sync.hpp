#pragma once
#include "core.hpp"
#include "feedback.hpp"

namespace mrzh {
struct Camera {
  SentMotion::Response hand,automatic;
  // The ready-clock fit already includes the typical desktop age. Only
  // compensate its deviation, never the full age or the OS send time twice.
  float reference_ms{6.f};
  float age_weight{.25f};
  SentMotion::Response for_frame(double age_ms,float weight=1.f) const {
    auto r=automatic;
    if(reference_ms<=0 || !std::isfinite(age_ms) || age_ms<0)return r;
    const float correction=std::clamp(weight*age_weight*(float(age_ms)-reference_ms),-6.f,6.f);
    r.delay_ms=std::clamp(r.delay_ms+correction,12.f,96.f);
    return r;
  }
};
// Physical key state only. A key transition can qualify an observed change,
// never create a displacement or reset the track.
struct MotionKeys {
  static constexpr unsigned dash=8;
  unsigned held{},pressed{};
  SentMotion::XY hint{};
};
class MotionHints {
 public:
  MotionKeys sample(unsigned held,SentMotion::Time now);
 private:
  unsigned previous_{};
  std::optional<SentMotion::Time> dash_pressed_;
};
enum class NearPolicy { near2, balanced, tight, hold };
struct SyncFrame {
  using XY=SentMotion::XY;
  SentMotion::Sample hand,automatic;
  XY camera{},velocity{},lead{},command{},closing{};
  MotionKeys keys{};
  XY confidence{},key_cut{},brake{};
  float age_ms{},near_factor{},far_factor{};
  float range_gain{1.f}; // Mid/far ring correction only; never used for prediction or budgets.
  XY restraint{},pursuit{};
  XY hold_delta{},catchup_gain{},stall{},turn_cut{};
  float near_chase_y{}; // blend weight before turn reduction and send limits
  NearPolicy policy{NearPolicy::balanced};
  XY approach{};
  XY hold_px{}; // signed change in lead, before pending credit and send limits
  bool fresh{true},tracking_active{true};
  SentMotion::XY pending() const{return {automatic.pending[0]+hand.pending[0],automatic.pending[1]+hand.pending[1]};}
  static SentMotion::Response output_response(SentMotion::Response measured);
  void observe_closing(XY previous,XY error,float delay);
  SentMotion::Budget budget(SentMotion::Time ready,SentMotion::Response response) const{
    return budget(ready,response,response);
  }
  SentMotion::Budget budget(SentMotion::Time ready,SentMotion::Response response,SentMotion::Response frame) const{
    auto guard=closing;
    for(int a=0;a<2;++a)guard[a]=std::max(guard[a],restraint[a]);
    return {ready,command,true,output_response(response),hand.pending,lead,true,
            state==acquired || state==resumed,frame,guard,pursuit,approach,
            policy==NearPolicy::tight?.88f:.8f,policy==NearPolicy::tight?.96f:0.f};
  }
  XY drive(AimmyPointerMotion& controller,SentMotion::Response response,float dt,float y_scale) const;
  enum State { idle, acquired, continued, holding, resumed, ambiguous, repeated } state{};
};
// All positions are in crop pixels. Velocity is in pixels/ms; camera is the
// estimated movement already visible since the previous accepted observation.
class SyncTrack {
 public:
  using Time=SentMotion::Time;
  using XY=SentMotion::XY;
  std::optional<Detection> update(const std::vector<Detection>& points,XY center,
      int preferred,bool lock,float radius,Time ready,float delay,SyncFrame& row);
  // Timing for this frame must be chosen before association. Use only
  // the last confirmed badge gap and speed, not an unconfirmed candidate.
  float timing_weight() const;
  Time observation(Time ready,float shift_ms) const;
  void reset(){*this=SyncTrack{};}
 private:
  struct Point {Time t; XY world,error,automatic;};
  float near_lead(const SyncFrame& row,int axis,Time ready,float error,float world) const;
  // Timers refer to observed output, not a request that may have been limited.
  struct AxisHistory {
    int direction{};
    float since_send{1000},since_turn{1000},stall{};
  };
  std::array<AxisHistory,2> history_{};
  std::array<long long,2> previous_counts_{};
  std::array<Point,16> samples_{};
  int count_{};
  std::optional<Detection> last_;
  Time last_time_{},segment_start_{};
  XY last_camera_{},velocity_{},lag_ms_{};
  bool missing_{};
};
}
