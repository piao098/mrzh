#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <windows.h>
#include "core.hpp"
#include "dxgi_capture.hpp"
namespace mrzh {
struct PanelSettings {
  float confidence{0.45F},iou{0.45F};
  float kp_x{0.37F},kd_x{0.50F},kp_y{0.28F},kd_y{0.50F};
  float max_output{80.0F},deadzone{1.5F};
  float process_noise{18.0F},measurement_noise{12.0F};
  float output_scale{0.15F},output_max_step{12.0F};
  int preferred_class{0};
  bool overlay_enabled{true};
};
class PreviewWindow {
 public:
  PreviewWindow(int width,int height,int window_x,int window_y,const PanelSettings& initial);
  ~PreviewWindow();
  bool pump();
  PanelSettings settings() const;
  bool consume_save_request();
  bool consume_reset_request();
  bool consume_bind_request();
  bool output_armed() const;
  void set_output_armed(bool enabled);
  void set_hotkey_status(bool enabled,const std::wstring& name,bool binding);
  void set_output_status(const std::wstring& text,bool warning);
  void set_overlay_available(bool available,const std::wstring& reason=L"");
  [[nodiscard]] const std::wstring& close_reason() const{return close_reason_;}
  void update(const Frame& frame,const std::vector<Detection>& detections,const std::optional<Detection>& target,const std::optional<std::array<float,2>>& predicted,float control_x,float control_y,double inference_ms,const std::string& provider);
 private:
  static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam);
  HWND create_slider(int id,const wchar_t* name,int minimum,int maximum,int value,int y);
  void update_labels();
  void paint(HDC dc);
  HWND window_{},confidence_{},iou_{},kp_x_{},kd_x_{},kp_y_{},kd_y_{},max_output_{},deadzone_{},process_noise_{},measurement_noise_{},output_scale_{},output_max_step_{},class_combo_{},status_{},hotkey_label_{},bind_button_{},output_enable_{},output_status_{},overlay_enable_{};
  HFONT status_font_{};
  HDC frame_dc_{};
  HBITMAP frame_bitmap_{};
  HGDIOBJ frame_old_bitmap_{};
  int preview_width_{},preview_height_{};
  Frame frame_; std::vector<Detection> detections_; std::optional<Detection> target_; std::optional<std::array<float,2>> predicted_;
  float control_x_{},control_y_{}; double inference_ms_{}; std::string provider_;
  bool open_{true},save_request_{false},reset_request_{false},bind_request_{false},aim_enabled_{false},binding_{false},escape_release_required_{false},output_warning_{false};
  std::wstring close_reason_;
};
}
