#pragma once
#include "core.hpp"
#include "feedback.hpp"

namespace mrzh {
struct Camera {
  SentMotion::Response hand,automatic;
};
// Physical key state only. A key transition can qualify an observed change,
// never create a displacement or reset the track.
struct MotionKeys {
  enum : unsigned { jump=4, dash=8 };
  unsigned held{},pressed{};
  SentMotion::XY hint{};
};
class MotionHints {
 public:
  MotionKeys sample(unsigned held,SentMotion::Time now);
 private:
  unsigned previous_{};
  std::array<std::optional<SentMotion::Time>,2> changed_{};
};
struct SyncFrame {
  using XY=SentMotion::XY;
  SentMotion::Sample hand,automatic;
  XY camera{},velocity{},lead{},command{},closing{};
  MotionKeys keys{};
  XY confidence{},key_cut{},brake{};
  float age_ms{},near_factor{},far_factor{};
  XY restraint{},pursuit{};
  bool fresh{true};
  SentMotion::XY pending() const{return {automatic.pending[0]+hand.pending[0],automatic.pending[1]+hand.pending[1]};}
  static SentMotion::Response output_response(SentMotion::Response measured);
  void observe_closing(XY previous,XY error,float delay);
  SentMotion::Budget budget(SentMotion::Time ready,SentMotion::Response response) const{
    auto guard=closing;
    for(int a=0;a<2;++a)guard[a]=std::max(guard[a],restraint[a]);
    return {ready,command,true,output_response(response),hand.pending,lead,true,
            state==acquired || state==resumed,response,guard,pursuit};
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
  void reset(){*this=SyncTrack{};}
 private:
  struct Point {Time t; XY world,error;};
  std::array<Point,16> samples_{};
  int count_{};
  std::optional<Detection> last_;
  Time last_time_{};
  XY last_camera_{},velocity_{};
  bool missing_{};
};
}
