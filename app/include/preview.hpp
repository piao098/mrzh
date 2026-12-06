#pragma once
#include <array>
#include <optional>
#include <vector>
#include <windows.h>
#include "core.hpp"
#include "dxgi_capture.hpp"
namespace mrzh {
class PreviewWindow {
 public:
  PreviewWindow(int width,int height); ~PreviewWindow();
  bool pump();
  void update(const Frame& frame,const std::vector<Detection>& detections,const std::optional<Detection>& target,const std::optional<std::array<float,2>>& predicted,float control_x,float control_y);
 private:
  static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam);
  void paint(HDC dc);
  HWND window_{}; Frame frame_; std::vector<Detection> detections_; std::optional<Detection> target_; std::optional<std::array<float,2>> predicted_; float control_x_{},control_y_{}; bool open_{true};
};
}
