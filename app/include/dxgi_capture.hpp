#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
namespace mrzh {
struct Frame { int width{}, height{}; std::vector<std::uint8_t> bgra; };
class DxgiCapture {
 public:
  DxgiCapture(int output_index, int width, int height);
  bool grab(Frame& frame, int timeout_ms, std::string& error);
  [[nodiscard]] const std::string& description() const{return description_;}
 private:
  Microsoft::WRL::ComPtr<ID3D11Device> device_;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
  Microsoft::WRL::ComPtr<IDXGIOutputDuplication> duplication_;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> staging_;
  std::string description_;
  int width_{}, height_{}, source_x_{}, source_y_{};
};
}
