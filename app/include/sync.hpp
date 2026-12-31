#pragma once
#include "core.hpp"
#include "feedback.hpp"

namespace mrzh {
struct Camera {
  SentMotion::Response hand,automatic;
};
struct SyncFrame {
  using XY=SentMotion::XY;
  SentMotion::Sample hand,automatic;
  XY camera{},velocity{},lead{},command{};
  float age_ms{};
  SentMotion::XY pending() const{return {automatic.pending[0]+hand.pending[0],automatic.pending[1]+hand.pending[1]};}
  SentMotion::Budget budget(SentMotion::Time ready,SentMotion::Response response) const{
    return {ready,command,true,response,hand.pending,lead,true};
  }
  XY drive(AimmyPointerMotion& controller,SentMotion::Response response,float dt,float y_scale) const;
  enum State { idle, acquired, continued, holding, resumed, ambiguous } state{};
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
  struct Point {Time t; XY world;};
  std::array<Point,16> samples_{};
  int count_{};
  std::optional<Detection> last_;
  Time last_time_{};
  XY last_camera_{},velocity_{};
  bool missing_{};
};
}
