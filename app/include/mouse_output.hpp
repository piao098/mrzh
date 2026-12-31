#pragma once
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include "core.hpp"
#include "feedback.hpp"

namespace mrzh {
enum class MouseMoveResult { idle,queued };
enum class MouseEventStatus { sent, rejected, replaced, reset_dropped, shutdown_dropped, limited };

struct MouseOutputEvent {
  std::uint64_t sequence{};
  std::uint64_t frame_id{};
  std::array<int,2> requested{};
  std::array<int,2> sent{};
  MouseEventStatus status{MouseEventStatus::rejected};
  std::uint32_t error{};
  unsigned int send_count{};
  std::uintptr_t target_window{};
  std::chrono::steady_clock::time_point requested_at{};
  std::chrono::steady_clock::time_point completed_at{};
  std::chrono::steady_clock::time_point send_at{};
};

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
  // Called under the output lock: enqueue only, never do I/O or reenter MouseOutput.
  using EventSink=std::function<void(const MouseOutputEvent&)>;
  MouseOutput(std::wstring executable_name,std::wstring window_class={},EventSink sink={});
  MouseOutput(TargetResolver resolver,ForegroundChecker foreground_checker,InputSender input_sender,EventSink sink={});
  ~MouseOutput();
  MouseOutput(const MouseOutput&)=delete;
  MouseOutput& operator=(const MouseOutput&)=delete;
  void configure(float scale,float max_step);
  MouseMoveResult move(float x,float y,std::uint64_t frame_id=0,std::uint64_t* sequence=nullptr,
                       std::optional<SentMotion::Budget> budget={});
  void reset(bool keep_sent_history=false);
  [[nodiscard]] std::array<int,2> last_delta() const;
  [[nodiscard]] MouseOutputSnapshot snapshot() const;
  [[nodiscard]] SentMotion::Sample sample(SentMotion::Time ready,SentMotion::Response response) const;
  [[nodiscard]] SentMotion::XY unseen(SentMotion::Time ready) const;
 private:
  struct PendingMove {
    std::array<int,2> delta{};
    std::uint64_t sequence{},frame_id{};
    std::chrono::steady_clock::time_point requested_at{};
    std::optional<SentMotion::Budget> budget;
  };
  void run(std::stop_token stop);
  void discard_pending(MouseEventStatus reason);
  float scale_{0.15F},max_step_{12.0F};
  RelativeMotionAccumulator motion_;
  SentMotion sent_motion_;
  mutable std::mutex mutex_;
  std::condition_variable work_ready_;
  std::condition_variable send_finished_;
  std::optional<PendingMove> pending_;
  EventSink sink_;
  std::uint64_t next_sequence_{};
  std::array<int,2> last_requested_{};
  std::array<int,2> last_sent_{};
  std::uint64_t queued_count_{};
  std::uint64_t sent_count_{};
  std::uint64_t failed_count_{};
  std::uint64_t dropped_count_{};
  SentMotion::Time last_success_{};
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
