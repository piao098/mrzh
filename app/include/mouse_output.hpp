#pragma once
#include <array>
#include "core.hpp"

namespace mrzh {
enum class MouseMoveResult { idle,sent,send_failed };

class MouseOutput {
 public:
  void configure(float scale,float max_step);
  MouseMoveResult move(float x,float y);
  void reset();
  [[nodiscard]] std::array<int,2> last_delta() const{return last_delta_;}
 private:
  float scale_{0.15F},max_step_{12.0F};
  RelativeMotionAccumulator motion_;
  std::array<int,2> last_delta_{};
};
}
