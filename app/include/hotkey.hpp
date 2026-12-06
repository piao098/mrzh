#pragma once
#include <optional>
#include <string>
#include "core.hpp"
namespace mrzh {
class Hotkey {
 public:
  explicit Hotkey(int virtual_key,bool enabled=false):virtual_key_(virtual_key),latch_(enabled){}
  bool poll_toggle();
  void begin_capture();
  std::optional<int> poll_capture();
  [[nodiscard]] bool capturing() const{return capturing_;}
  [[nodiscard]] bool enabled() const{return latch_.enabled();}
  [[nodiscard]] int key() const{return virtual_key_;}
  void set_enabled(bool enabled){latch_.set_enabled(enabled);}
  static std::wstring name(int virtual_key);
 private:
  static bool down(int virtual_key);
  int virtual_key_;
  ToggleLatch latch_;
  bool capturing_{false},released_{false},suppress_until_release_{false};
};
}
