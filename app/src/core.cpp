#include "core.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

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

ResponseController::ResponseController(float response_ms,float pixels_per_count,float adaptation,float max_output,float deadzone,float output_scale)
  :response_ms_(response_ms),configured_pixels_per_count_(pixels_per_count),adaptation_(adaptation),max_output_(max_output),deadzone_(deadzone),output_scale_(output_scale),estimated_pixels_per_count_(pixels_per_count){}
void ResponseController::configure(float response_ms,float pixels_per_count,float adaptation,float max_output,float deadzone,float output_scale){
  response_ms_=std::clamp(response_ms,10.0F,200.0F);const float next_pixels_per_count=std::clamp(pixels_per_count,0.05F,8.0F);adaptation_=std::clamp(adaptation,0.0F,1.0F);max_output_=std::max(1.0F,max_output);deadzone_=std::max(0.0F,deadzone);output_scale_=std::clamp(output_scale,0.05F,2.0F);
  if(!std::isfinite(estimated_pixels_per_count_)||std::abs(next_pixels_per_count-configured_pixels_per_count_)>0.0001F){estimated_pixels_per_count_=next_pixels_per_count;previous_error_.reset();pending_counts_.clear();calibrated_=false;}configured_pixels_per_count_=next_pixels_per_count;
}
float ResponseController::step(float error,float dt,int previous_applied_count){
  dt=std::clamp(dt,0.001F,0.05F);
  for(auto& pending:pending_counts_)pending.age+=dt;
  if(std::abs(previous_applied_count)>=3)pending_counts_.push_back({static_cast<float>(previous_applied_count),0.0F});
  if(previous_error_){
    const float observed_shift=*previous_error_-error;
    int best_index=-1;float best_score=std::numeric_limits<float>::max(),best_observed=0;
    if(std::abs(observed_shift)>=1.0F){
      for(size_t index=0;index<pending_counts_.size();++index){
        const auto& pending=pending_counts_[index];if(observed_shift*pending.count<=0)continue;
        const float observed=observed_shift/pending.count;if(observed<0.05F||observed>8.0F)continue;
        const float score=std::abs(std::log(observed/std::max(0.05F,estimated_pixels_per_count_)));
        if(score<best_score){best_score=score;best_index=static_cast<int>(index);best_observed=observed;}
      }
    }
    if(best_index>=0){const float rate=calibrated_?std::min(adaptation_,0.50F):std::min(std::max(adaptation_,0.25F),0.65F);estimated_pixels_per_count_=std::clamp(estimated_pixels_per_count_*(1.0F-rate)+best_observed*rate,0.05F,8.0F);pending_counts_.erase(pending_counts_.begin()+best_index);calibrated_=true;}
  }
  pending_counts_.erase(std::remove_if(pending_counts_.begin(),pending_counts_.end(),[](const PendingCount& value){return value.age>0.05F;}),pending_counts_.end());
  previous_error_=error;
  float pending_count=0;for(const auto& pending:pending_counts_)pending_count+=pending.count;
  const float effective_error=error-pending_count*estimated_pixels_per_count_;
  if(std::abs(error)<=deadzone_&&std::abs(effective_error)<=deadzone_)return 0;
  const float response_seconds=std::max(0.01F,response_ms_*0.001F);
  const float base_fraction=1.0F-std::exp(-5.3F*dt/response_seconds);
  const float frame_fraction=std::clamp(base_fraction*output_scale_,0.01F,1.0F);
  float raw_count=effective_error*frame_fraction/std::max(0.05F,estimated_pixels_per_count_);
  if(!calibrated_){const float pending_pixels=std::abs(pending_count*estimated_pixels_per_count_);const float allowed_pending_pixels=std::max(4.0F,std::abs(error)*0.25F);const float available_pixels=std::max(0.0F,allowed_pending_pixels-pending_pixels);const float available_count=available_pixels/std::max(0.05F,estimated_pixels_per_count_);raw_count=std::clamp(raw_count,-available_count,available_count);}
  return std::clamp(raw_count,-max_output_,max_output_);
}
void ResponseController::reset(){previous_error_.reset();pending_counts_.clear();}

std::optional<Detection> TargetLock::select(const std::vector<Detection>& detections,float center_x,float center_y,int preferred_class,bool enabled,float radius,int lost_tolerance){
  if(!enabled){reset();return select_target(detections,center_x,center_y,preferred_class);}
  if(locked_target_){
    const Detection* best=nullptr;float best_distance=0;const float radius_squared=radius*radius;
    for(const auto& item:detections){if(item.class_id!=locked_target_->class_id)continue;const float dx=item.center_x()-locked_target_->center_x(),dy=item.center_y()-locked_target_->center_y(),distance=dx*dx+dy*dy;if(distance>radius_squared)continue;if(!best||distance<best_distance){best=&item;best_distance=distance;}}
    if(best){locked_target_=*best;lost_frames_=0;return locked_target_;}
    if(++lost_frames_<=std::max(0,lost_tolerance))return std::nullopt;
    reset();
  }
  auto selected=select_target(detections,center_x,center_y,preferred_class);if(selected){locked_target_=selected;lost_frames_=0;}return selected;
}
void TargetLock::reset(){locked_target_.reset();lost_frames_=0;}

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
