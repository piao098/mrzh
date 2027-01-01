#pragma once
#include <filesystem>
#include <fstream>
#include <variant>
#include "mouse_output.hpp"
#include "pair_detector.hpp"
#include "preview.hpp"

namespace mrzh {
using Tick = std::chrono::steady_clock::time_point;
struct FrameTrace {
  std::uint64_t frame{},sequence{};
  Tick grab_start,ready,decision;
  unsigned accumulated{};
  double present_age_ms{}, inference_ms{}, dt_ms{};
  double acquire_ms{}, copy_submit_ms{}, map_wait_ms{}, row_copy_ms{};
  double consumer_wait_ms{},auto_delay_ms{};
  // Work since the preceding decision, attributed to the next acquired frame.
  double pump_ms{},settings_ms{},prior_calibration_ms{},prior_visual_ms{};
  std::uint64_t capture_skipped{},desktop_sequence{};
  unsigned pointer_only_skipped{};
  int left{},top{},width{},height{},focus{},focus_height{};
  unsigned timeouts{};
  PairStats stats;
  int detections{};
  std::optional<Detection> target;
  bool aim{},armed{},crop_repeat{},probe{};
  float control_x{},control_y{};
  SentMotion::XY unseen{};
  SyncFrame sync;
  PanelSettings settings;
};

// Outlives MouseOutput, including the sender's last callback during shutdown.
class Trace {
 public:
  using Record=std::variant<FrameTrace,MouseOutputEvent>;
  explicit Trace(const std::filesystem::path& root);
  ~Trace();
  void record(const Record& record) noexcept;
  const std::filesystem::path& directory() const {return directory_;}
 private:
  void run();
  void write(const FrameTrace&);
  void write(const MouseOutputEvent&);
  double ms(Tick time) const;
  std::string local(Tick time) const;
  const Tick origin_=std::chrono::steady_clock::now();
  const std::chrono::system_clock::time_point wall_=std::chrono::system_clock::now();
  std::filesystem::path directory_;
  std::ofstream frames_,moves_;
  static constexpr size_t capacity=2048;
  std::vector<Record> pending_,batch_;
  std::mutex mutex_;
  std::condition_variable ready_;
  std::uint64_t lost_{};
  bool stopping_{};
  std::thread writer_;
};
}
