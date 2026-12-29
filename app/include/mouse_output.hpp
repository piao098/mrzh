#pragma once
#include <array>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include "core.hpp"

namespace mrzh {
enum class MouseMoveResult { idle,queued };

struct MouseOutputSnapshot {
  std::array<int,2> last_requested{};
  std::array<int,2> last_sent{};
  std::uint64_t queued_count{};
  std::uint64_t sent_count{};
  std::uint64_t failed_count{};
  std::uint64_t dropped_count{};
  long long sent_x{};
  long long sent_y{};
  unsigned int last_send_count{};
  std::uint32_t last_error{};
  std::uintptr_t target_window{};
  bool pending{};
};

struct WindowTarget {
  std::uintptr_t handle{};
  int width{};
  int height{};
};

class MouseOutput {
 public:
  using TargetResolver=std::function<WindowTarget()>;
  using ForegroundChecker=std::function<bool(std::uintptr_t)>;
  using InputSender=std::function<unsigned int(int,int)>;
  MouseOutput(std::wstring executable_name,std::wstring window_class={});
  MouseOutput(TargetResolver resolver,ForegroundChecker foreground_checker,InputSender input_sender);
  ~MouseOutput();
  MouseOutput(const MouseOutput&)=delete;
  MouseOutput& operator=(const MouseOutput&)=delete;
  void configure(float scale,float max_step);
  MouseMoveResult move(float x,float y);
  void reset();
  [[nodiscard]] std::array<int,2> last_delta() const;
  [[nodiscard]] MouseOutputSnapshot snapshot() const;
 private:
  void run(std::stop_token stop);
  float scale_{0.15F},max_step_{12.0F};
  RelativeMotionAccumulator motion_;
  mutable std::mutex mutex_;
  std::condition_variable work_ready_;
  std::condition_variable send_finished_;
  std::optional<std::array<int,2>> pending_;
  std::array<int,2> last_requested_{};
  std::array<int,2> last_sent_{};
  std::uint64_t queued_count_{};
  std::uint64_t sent_count_{};
  std::uint64_t failed_count_{};
  std::uint64_t dropped_count_{};
  long long sent_x_{};
  long long sent_y_{};
  unsigned int last_send_count_{};
  std::uint32_t last_error_{};
  std::uintptr_t target_window_{};
  bool in_flight_{};
  TargetResolver resolve_target_;
  ForegroundChecker is_foreground_;
  InputSender send_input_;
  std::jthread worker_;
};
}
