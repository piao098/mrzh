#include "core.hpp"
#include <algorithm>
#include <cmath>

namespace mrzh {
float iou(const Detection& a, const Detection& b) {
  const float left = std::max(a.x1, b.x1), top = std::max(a.y1, b.y1);
  const float right = std::min(a.x2, b.x2), bottom = std::min(a.y2, b.y2);
  const float intersection = std::max(0.0F, right-left) * std::max(0.0F, bottom-top);
  const float area_a = std::max(0.0F, a.x2-a.x1) * std::max(0.0F, a.y2-a.y1);
  const float area_b = std::max(0.0F, b.x2-b.x1) * std::max(0.0F, b.y2-b.y1);
  const float total = area_a + area_b - intersection;
  return total > 0 ? intersection / total : 0;
}

std::vector<Detection> nms(std::vector<Detection> detections, float threshold) {
  std::sort(detections.begin(), detections.end(), [](const auto& a, const auto& b){ return a.confidence > b.confidence; });
  std::vector<Detection> kept;
  std::vector<bool> removed(detections.size(), false);
  for (size_t i=0; i<detections.size(); ++i) {
    if (removed[i]) continue;
    kept.push_back(detections[i]);
    for (size_t j=i+1; j<detections.size(); ++j)
      if (!removed[j] && detections[i].class_id == detections[j].class_id && iou(detections[i], detections[j]) > threshold) removed[j] = true;
  }
  return kept;
}

std::optional<Detection> select_target(const std::vector<Detection>& detections, float cx, float cy, int preferred_class) {
  const Detection* best = nullptr;
  float best_distance = 0;
  bool preferred_found = false;
  for (const auto& item : detections) {
    const bool preferred = item.class_id == preferred_class;
    if (preferred_found && !preferred) continue;
    const float dx = item.center_x()-cx, dy = item.center_y()-cy, distance = dx*dx + dy*dy;
    if (!best || (preferred && !preferred_found) || distance < best_distance) {
      best = &item; best_distance = distance; preferred_found = preferred;
    }
  }
  return best ? std::optional<Detection>(*best) : std::nullopt;
}
bool should_close_from_escape(bool binding,bool escape_down,bool panel_foreground,bool release_required){return !binding&&escape_down&&panel_foreground&&!release_required;}

PDController::PDController(float kp, float kd, float max_output, float deadzone)
  : kp_(kp), kd_(kd), max_output_(max_output), deadzone_(deadzone) {}
float PDController::step(float error, float dt) {
  dt = std::max(dt, 0.001F);
  if (std::abs(error) <= deadzone_) { previous_error_ = error; return 0; }
  const float derivative = previous_error_ ? (error-*previous_error_)/dt : 0;
  previous_error_ = error;
  return std::clamp(kp_*error + kd_*derivative, -max_output_, max_output_);
}
void PDController::configure(float kp,float kd,float max_output,float deadzone){kp_=kp;kd_=kd;max_output_=max_output;deadzone_=deadzone;}
void PDController::reset(){previous_error_.reset();}

KalmanTracker::KalmanTracker(float process_noise, float measurement_noise)
  : process_noise_(process_noise), measurement_noise_(measurement_noise) {
  for (int i=0; i<4; ++i) covariance_[i][i] = 100;
}
void KalmanTracker::configure(float process_noise,float measurement_noise){process_noise_=process_noise;measurement_noise_=measurement_noise;}
void KalmanTracker::reset(){initialized_=false;state_={};covariance_={};for(int i=0;i<4;++i)covariance_[i][i]=100;}
std::array<float,2> KalmanTracker::update(float mx, float my, float dt_value) {
  const double dt = std::clamp(static_cast<double>(dt_value), 0.001, 0.25);
  if (!initialized_) { state_[0]=mx; state_[1]=my; initialized_=true; return {mx,my}; }
  const std::array<std::array<double,4>,4> transition{{{{1,0,dt,0}},{{0,1,0,dt}},{{0,0,1,0}},{{0,0,0,1}}}};
  std::array<double,4> predicted{};
  for (int i=0;i<4;++i) for(int j=0;j<4;++j) predicted[i]+=transition[i][j]*state_[j];
  state_=predicted;
  std::array<std::array<double,4>,4> temp{}, next{};
  for(int i=0;i<4;++i) for(int j=0;j<4;++j) for(int k=0;k<4;++k) temp[i][j]+=transition[i][k]*covariance_[k][j];
  for(int i=0;i<4;++i) for(int j=0;j<4;++j) for(int k=0;k<4;++k) next[i][j]+=temp[i][k]*transition[j][k];
  for(int i=0;i<4;++i) next[i][i]+=process_noise_*dt;
  covariance_=next;
  const double s00=covariance_[0][0]+measurement_noise_, s01=covariance_[0][1];
  const double s10=covariance_[1][0], s11=covariance_[1][1]+measurement_noise_;
  const double determinant=s00*s11-s01*s10;
  const double inv00=s11/determinant, inv01=-s01/determinant, inv10=-s10/determinant, inv11=s00/determinant;
  std::array<std::array<double,2>,4> gain{};
  for(int i=0;i<4;++i){ gain[i][0]=covariance_[i][0]*inv00+covariance_[i][1]*inv10; gain[i][1]=covariance_[i][0]*inv01+covariance_[i][1]*inv11; }
  const double rx=mx-state_[0], ry=my-state_[1];
  for(int i=0;i<4;++i) state_[i]+=gain[i][0]*rx+gain[i][1]*ry;
  const auto old=covariance_;
  for(int i=0;i<4;++i) for(int j=0;j<4;++j) covariance_[i][j]=old[i][j]-gain[i][0]*old[0][j]-gain[i][1]*old[1][j];
  return {static_cast<float>(state_[0]), static_cast<float>(state_[1])};
}
bool ToggleLatch::update(bool key_down){const bool changed=key_down&&!previous_down_;if(changed)enabled_=!enabled_;previous_down_=key_down;return changed;}
std::array<int,2> RelativeMotionAccumulator::step(float x,float y,float scale,float max_step){
  const float limit=std::max(0.0F,max_step),gain=std::max(0.0F,scale);
  remainder_x_+=std::clamp(x*gain,-limit,limit);remainder_y_+=std::clamp(y*gain,-limit,limit);
  const int move_x=static_cast<int>(remainder_x_),move_y=static_cast<int>(remainder_y_);
  remainder_x_-=static_cast<float>(move_x);remainder_y_-=static_cast<float>(move_y);
  return {move_x,move_y};
}
void RelativeMotionAccumulator::reset(){remainder_x_=0;remainder_y_=0;}
}
