#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <windows.h>
#include "core.hpp"
#include "sync.hpp"
#include "repeat.hpp"
#include "dxgi_capture.hpp"
namespace mrzh {
struct PanelSettings {
  float confidence{0.45F},iou{0.45F};
  float aimmy_sensitivity{0.80F},ema_smoothing{0.50F},exponential_edge_boost{8.0F},exponential_min_speed{2.0F},y_rate_multiplier{1.0F},max_speed{200.0F};
  int mouse_jitter{4},movement_path{0};
  bool ema_enabled{false};
  float process_noise{18.0F},measurement_noise{12.0F};
  int preferred_class{0};
  float lock_radius{200.0F};
  bool single_target_lock{true};
  bool overlay_enabled{true};
};
class PreviewWindow {
 public:
  PreviewWindow(int width,int height,int window_x,int window_y,const PanelSettings& initial,bool paired);
  ~PreviewWindow();
  bool pump();
  void read_mouse(HWND game);
  bool raw_available() const{return raw_available_;}
  bool keyboard_available() const{return keyboard_available_;}
  RepeatKeys repeat;
  void update_repeat(HWND game,int toggle,bool paused);
  SentMotion hand;
  std::optional<bool> consume_calibration(); // true: program, false: hand
  void calibration_status(const std::wstring& status,bool running);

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
  HWND input_game_{},calibrate_{},auto_calibrate_{},calibration_label_{};
  std::optional<bool> calibration_request_;
  bool raw_available_{},keyboard_available_{};
  HWND repeat_game_{};
  HWND window_{},confidence_{},iou_{},aimmy_sensitivity_{},mouse_jitter_{},ema_smoothing_{},exponential_edge_boost_{},exponential_min_speed_{},y_rate_multiplier_{},max_speed_{},process_noise_{},measurement_noise_{},path_combo_{},ema_enable_{},class_combo_{},status_{},hotkey_label_{},bind_button_{},output_enable_{},output_status_{},overlay_enable_{};
  HFONT status_font_{};
  HDC frame_dc_{};
  HBITMAP frame_bitmap_{};
  HGDIOBJ frame_old_bitmap_{};
  int preview_width_{},preview_height_{};
  float lock_radius_{200.0F};
  bool single_target_lock_{true};
  bool paired_{};
  const Frame* frame_{}; std::vector<Detection> detections_; std::optional<Detection> target_; std::optional<std::array<float,2>> predicted_;
  float control_x_{},control_y_{}; double inference_ms_{}; std::string provider_;
  bool open_{true},save_request_{false},reset_request_{false},bind_request_{false},aim_enabled_{false},binding_{false},output_warning_{false};
  std::wstring close_reason_,hotkey_name_,output_text_;
  bool hotkey_initialized_{};
};
}
