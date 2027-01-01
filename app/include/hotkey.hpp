#pragma once
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <windows.h>

namespace mrzh {
class Hotkey {
 public:
  using KeyReader=bool (*)(int);
  static bool down(int virtual_key);
  explicit Hotkey(int virtual_key,KeyReader read=down):virtual_key_(virtual_key),read_(read){}
  struct Events {unsigned presses{};bool stop{},activated{};};
  void start_sampling();
  void sample();
  [[nodiscard]] Events refresh(bool toggle=true);
  void begin_capture();
  std::optional<int> poll_capture();
  [[nodiscard]] bool capturing() const{return capturing_;}
  [[nodiscard]] bool enabled() const{return enabled_;}
  [[nodiscard]] int key() const{return virtual_key_;}
  static std::wstring name(int virtual_key);
 private:
  void sample_locked();
  std::mutex mutex_;
  int virtual_key_;
  KeyReader read_;
  // Only the main loop applies events. Both readers share one edge history.
  bool enabled_{false};
  bool capturing_{false},released_{false},was_down_{true};
  Events pending_{};
  std::jthread worker_;
};
}
