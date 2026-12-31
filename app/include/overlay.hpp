#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <windows.h>
#include "core.hpp"

namespace mrzh {
bool matches_game(HWND window,const std::wstring& executable,const std::wstring& window_class);
class OverlayWindow {
 public:
  OverlayWindow(int x,int y,int width,int height);
  ~OverlayWindow();
  [[nodiscard]] bool available() const{return available_;}
  [[nodiscard]] const std::wstring& unavailable_reason() const{return unavailable_reason_;}
  void set_enabled(bool enabled);
  // Only the app's own overlay may be raised; never activate a window.
  std::string maintain_order(HWND foreground,const std::wstring& executable,const std::wstring& window_class);
  void reposition(int x,int y,int width,int height);
  void update(const std::vector<Detection>& detections,const std::optional<Detection>& target,const std::optional<std::array<float,2>>& predicted,bool aim_enabled,float control_x,float control_y,float aimmy_sensitivity,float ema_smoothing,bool ema_enabled,int sent_x,int sent_y,double inference_ms);
 private:
  static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam);
  void paint(HDC dc);
  HWND window_{};
  int width_{},height_{};
  bool available_{false},enabled_{false},aim_enabled_{false};
  std::wstring unavailable_reason_;
  std::vector<Detection> detections_;
  std::optional<Detection> target_;
  std::optional<std::array<float,2>> predicted_;
  float control_x_{},control_y_{};
  float aimmy_sensitivity_{},ema_smoothing_{};
  bool ema_enabled_{};
  int sent_x_{},sent_y_{};
  double inference_ms_{};
};
}
