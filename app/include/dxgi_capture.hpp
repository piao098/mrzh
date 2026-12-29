#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
namespace mrzh {
struct Frame { int width{}, height{}; std::vector<std::uint8_t> bgra; };
enum class CaptureResult { frame, timeout, recoverable_error, fatal_error };
class DxgiCapture {
 public:
  DxgiCapture(int output_index, int width, int height);
  CaptureResult grab(Frame& frame, int timeout_ms, std::string& error);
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
  Microsoft::WRL::ComPtr<ID3D11Device> device_;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
  Microsoft::WRL::ComPtr<IDXGIOutputDuplication> duplication_;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> staging_;
  std::string description_;
  int output_index_{},requested_width_{},requested_height_{};
  int desktop_left_{},desktop_top_{},desktop_width_{},desktop_height_{};
  int width_{}, height_{}, source_x_{}, source_y_{};
};
}
