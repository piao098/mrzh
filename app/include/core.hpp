#pragma once
#include <array>
#include <optional>
#include <vector>

namespace mrzh {
struct Detection {
  float x1{}, y1{}, x2{}, y2{}, confidence{};
  int class_id{};
  [[nodiscard]] float center_x() const { return (x1 + x2) * 0.5F; }
  [[nodiscard]] float center_y() const { return (y1 + y2) * 0.5F; }
};
float iou(const Detection& a, const Detection& b);
std::vector<Detection> nms(std::vector<Detection> detections, float threshold);
std::optional<Detection> select_target(const std::vector<Detection>& detections, float center_x, float center_y, int preferred_class);
bool should_close_from_escape(bool binding,bool escape_down,bool panel_foreground,bool release_required);

class PDController {
 public:
  PDController(float kp, float kd, float max_output, float deadzone);
  float step(float error, float dt);
  void configure(float kp,float kd,float max_output,float deadzone);
  void reset();
 private:
  float kp_, kd_, max_output_, deadzone_;
  std::optional<float> previous_error_;
};

class ResponseController {
 public:
  ResponseController(float response_ms,float pixels_per_count,float adaptation,float max_output,float deadzone,float output_scale);
  float step(float error,float dt,int previous_applied_count);
  void configure(float response_ms,float pixels_per_count,float adaptation,float max_output,float deadzone,float output_scale);
  void reset();
  [[nodiscard]] float estimated_pixels_per_count() const{return estimated_pixels_per_count_;}
 private:
  struct PendingCount { float count{},age{}; };
  float response_ms_,configured_pixels_per_count_,adaptation_,max_output_,deadzone_,output_scale_;
  float estimated_pixels_per_count_;
  std::optional<float> previous_error_;
  std::vector<PendingCount> pending_counts_;
  bool calibrated_{false};
};

class TargetLock {
 public:
  std::optional<Detection> select(const std::vector<Detection>& detections,float center_x,float center_y,int preferred_class,bool enabled,float radius,int lost_tolerance=3);
  void reset();
  [[nodiscard]] bool locked() const{return locked_target_.has_value();}
 private:
  std::optional<Detection> locked_target_;
  int lost_frames_{0};
};

class KalmanTracker {
 public:
  KalmanTracker(float process_noise, float measurement_noise);
  std::array<float, 2> update(float measured_x, float measured_y, float dt);
  void configure(float process_noise,float measurement_noise);
  void reset();
 private:
  bool initialized_{false};
  std::array<double, 4> state_{};
  std::array<std::array<double, 4>, 4> covariance_{};
  double process_noise_, measurement_noise_;
};

class ToggleLatch {
 public:
  explicit ToggleLatch(bool enabled=false):enabled_(enabled){}
  bool update(bool key_down);
  [[nodiscard]] bool enabled() const{return enabled_;}
  void set_enabled(bool enabled){enabled_=enabled;previous_down_=false;}
 private:
  bool enabled_{false},previous_down_{false};
};

class RelativeMotionAccumulator {
 public:
  std::array<int,2> step(float x,float y,float scale,float max_step);
  void reset();
 private:
  float remainder_x_{0},remainder_y_{0};
};
}
