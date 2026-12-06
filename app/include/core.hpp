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
