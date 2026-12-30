#pragma once
#include <memory>
#include "core.hpp"
#include "dxgi_capture.hpp"

namespace mrzh {
// At the measured close-range cap D=446 and icon diameter=161, a complete
// pair needs D/2 + diameter/2 ~= 304 horizontal pixels from torso center.
// The fitted torso drop is 172 px; adding the icon radius gives 253 vertically.
inline constexpr int pair_focus_size=1000;
inline constexpr CaptureMargin pair_margin{304,254};
// One interpreter per process, constructed and called on the capture thread.
class PairDetector {
 public:
  PairDetector();
  ~PairDetector();
  PairDetector(const PairDetector&) = delete;
  PairDetector& operator=(const PairDetector&) = delete;
  std::vector<Detection> infer(const Frame& frame, int screen_height,
                               float red, float blue, double& elapsed_ms, int focus_size);
 private:
  struct State;
  std::unique_ptr<State> state_;
};
}
