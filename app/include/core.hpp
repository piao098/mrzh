#pragma once
#include <array>
#include <optional>
#include <vector>

namespace mrzh {
struct BadgeCenters {
  int red_x, red_y, blue_x, blue_y;
  float red_score{}, blue_score{};
  int red_diameter{}, blue_diameter{};
  bool ring{};
};
struct Detection {
  float x1{}, y1{}, x2{}, y2{}, confidence{};
  int class_id{};
  std::optional<BadgeCenters> badges{};
  [[nodiscard]] float center_x() const { return (x1 + x2) * 0.5F; }
  [[nodiscard]] float center_y() const { return (y1 + y2) * 0.5F; }
};
float iou(const Detection& a, const Detection& b);
std::vector<Detection> nms(std::vector<Detection> detections, float threshold);
std::optional<Detection> select_target(const std::vector<Detection>& detections, float center_x, float center_y, int preferred_class);

enum class AimmyPath { cubic_bezier=0,exponential=1,linear=2,perlin_noise=3,axis_exponential=4,feedback=5,budget=6,fine=7,close_range=8,rapid=9,sync=10 };
constexpr bool uses_close_range(AimmyPath path){return path==AimmyPath::close_range||path==AimmyPath::rapid||path==AimmyPath::sync;}
constexpr bool uses_fine(AimmyPath path){return path==AimmyPath::fine||uses_close_range(path);}
constexpr bool uses_budget(AimmyPath path){return path==AimmyPath::budget||uses_fine(path);}
constexpr bool uses_feedback(AimmyPath path){return path==AimmyPath::feedback||uses_budget(path);}

class AimmyPointerMotion {
 public:
  AimmyPointerMotion(AimmyPath path=AimmyPath::cubic_bezier,float sensitivity=0.80F,bool ema_enabled=false,float ema_smoothing=0.50F,float exponential_edge_boost=8.0F,float exponential_min_speed=2.0F);
  std::array<int,2> step(float target_x,float target_y,float observed_x,float observed_y,float dt,int jitter_x=0,int jitter_y=0,std::array<float,2> unseen={},float fine_y_scale=1.f);
  std::array<float,2> output(float x,float y,float dt,int jitter_x,int jitter_y,std::array<float,2> unseen,float y_scale);
  void configure(AimmyPath path,float sensitivity,bool ema_enabled,float ema_smoothing,float exponential_edge_boost=8.0F,float exponential_min_speed=2.0F);
  void reset();
 private:
  struct Axis {
    int step(float command,float error,int jitter,float smoothing,float frames,double gain=1.);
    void reset(){filtered=0;remainder=0;direction=0;}
    double filtered{},remainder{};
    int direction{};
  };
  struct Turn {
    int sign{};
    float elapsed{};
    double weight(float error,float dt);
  };
  Turn turn_x_,turn_y_;
  float cadence_{};
  static std::array<float,2> command(AimmyPath path,float x,float y,float sensitivity,float exponential_edge_boost,float exponential_min_speed);
  AimmyPath path_;
  float sensitivity_,ema_smoothing_,exponential_edge_boost_,exponential_min_speed_;
  bool ema_enabled_,has_previous_{false};
  Axis x_,y_;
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

class RelativeMotionAccumulator {
 public:
  std::array<int,2> step(float x,float y,float scale,float max_step);
  void reset();
 private:
  float remainder_x_{0},remainder_y_{0};
};
}
