#pragma once
#include <memory>
#include "core.hpp"
#include "dxgi_capture.hpp"

namespace mrzh {
// One interpreter per process, constructed and called on the capture thread.
class PairDetector {
 public:
  PairDetector();
  ~PairDetector();
  PairDetector(const PairDetector&) = delete;
  PairDetector& operator=(const PairDetector&) = delete;
  std::vector<Detection> infer(const Frame& frame, int screen_height,
                               float red, float blue, double& elapsed_ms);
 private:
  struct State;
  std::unique_ptr<State> state_;
};
}
