#pragma once
#include <string>
#include "core.hpp"

namespace mrzh {
enum class MouseMoveResult { idle,no_allowed_process,foreground_mismatch,sent,send_failed };

class MouseOutput {
 public:
  void configure(std::wstring allowed_process,float scale,float max_step);
  MouseMoveResult move(float x,float y);
  void reset();
  [[nodiscard]] const std::wstring& allowed_process() const{return allowed_process_;}
  static std::wstring foreground_process_name();
 private:
  std::wstring allowed_process_;
  float scale_{0.15F},max_step_{12.0F};
  RelativeMotionAccumulator motion_;
};
}
