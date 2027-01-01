#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
namespace mrzh {
struct Frame {
  int width{}, height{};
  std::vector<std::uint8_t> bgra;
  unsigned accumulated{};
  double present_age_ms{-1}; // -1: no desktop presentation timestamp
  std::chrono::steady_clock::time_point presented_at{};
  std::chrono::steady_clock::time_point captured_at{};
  double consumer_wait_ms{};
  double acquire_ms{}, copy_submit_ms{}, map_wait_ms{}, row_copy_ms{};
  std::uint64_t capture_sequence{}, capture_skipped{};
  unsigned capture_timeouts{}, pointer_only_skipped{};
  std::uint64_t desktop_sequence{};
  bool same_crop(const Frame& other) const {
    if(width!=other.width||height!=other.height||bgra.size()!=other.bgra.size())return false;
    // Fast rejection only. Sparse probes alone can miss a moving badge.
    if(bgra.empty())return true;
    for(std::size_t i=1;i<=16;++i){
      const auto p=bgra.size()*i/17;
      if(bgra[p]!=other.bgra[p])return false;
    }
    return bgra==other.bgra;
  }
};
struct CaptureMargin {
  int x{}, y{}; // per side, expressed in 1440p pixels
  int pixels(int nominal, int display_height) const {
    return 2 * ((nominal * display_height + 1440) / 2880);
  }
};
enum class CaptureResult { frame, timeout, pointer_only, recoverable_error, fatal_error };
class DxgiCapture {
 public:
  DxgiCapture(int output_index, int width, int height, CaptureMargin margin={});
  CaptureResult grab(Frame& frame, int timeout_ms, std::string& error, bool skip_pointer_only=false);
  bool recover(std::string& error) noexcept;
  [[nodiscard]] const std::string& description() const{return description_;}
  [[nodiscard]] int desktop_left() const{return desktop_left_;}
  [[nodiscard]] int desktop_top() const{return desktop_top_;}
  [[nodiscard]] int desktop_height() const{return desktop_height_;}
  [[nodiscard]] int desktop_right() const{return desktop_left_+desktop_width_;}
  [[nodiscard]] int capture_left() const{return desktop_left_+source_x_;}
  [[nodiscard]] int capture_top() const{return desktop_top_+source_y_;}
  [[nodiscard]] int capture_right() const{return capture_left()+width_;}
  [[nodiscard]] int capture_width() const{return width_;}
  [[nodiscard]] int capture_height() const{return height_;}
 private:
  void initialize();
  std::uint64_t desktop_sequence_{};
  Microsoft::WRL::ComPtr<ID3D11Device> device_;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
  Microsoft::WRL::ComPtr<IDXGIOutputDuplication> duplication_;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> staging_;
  std::string description_;
  int output_index_{},requested_width_{},requested_height_{};
  CaptureMargin margin_;
  int desktop_left_{},desktop_top_{},desktop_width_{},desktop_height_{};
  int width_{}, height_{}, source_x_{}, source_y_{};
};

enum class CaptureSignal { frame, idle, recoverable_error, recovered, fatal_error };

// A single replaceable latest-frame slot. DXGI work stays on its producer
// thread; consumers exchange frame-buffer ownership and observe skipped frames.
class LatestCapture {
 public:
  LatestCapture(DxgiCapture& capture, int timeout_ms);
  ~LatestCapture();
  LatestCapture(const LatestCapture&)=delete;
  LatestCapture& operator=(const LatestCapture&)=delete;
  CaptureSignal next(Frame& frame, std::uint64_t& cursor, std::string& error, bool pump_panel=false);
 private:
  struct Signal { CaptureSignal kind; std::string error; };
  void run(std::stop_token stop);
  void signal(CaptureSignal kind, std::string error={});
  DxgiCapture& capture_;
  int timeout_ms_;
  std::mutex mutex_;
  std::condition_variable ready_;
  Frame latest_;
  std::uint64_t generation_{};
  bool available_{}, stopped_{};
  std::deque<Signal> signals_;
  std::jthread worker_;
};
}
