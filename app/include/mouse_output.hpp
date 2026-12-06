#pragma once
#include "core.hpp"

namespace mrzh {
enum class MouseMoveResult { idle,sent,send_failed };

class MouseOutput {
 public:
  void configure(float scale,float max_step);
  MouseMoveResult move(float x,float y);
  void reset();
 private:
  float scale_{0.15F},max_step_{12.0F};
  RelativeMotionAccumulator motion_;
};
}
