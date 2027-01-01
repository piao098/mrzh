#pragma once
#include <memory>
#include "core.hpp"
#include "sync.hpp"
#include "dxgi_capture.hpp"

namespace mrzh {
// Minimum support margin around accepted torso points at 1440p.
// At the measured close-range cap D=446 and icon diameter=161, the horizontal
// requirement is D/2 + diameter/2 ~= 304 px. The fitted vertical requirement
// is a 174px drop plus the 81px icon radius, rounded up to an even margin.
inline constexpr int pair_capture_size=1000;
inline constexpr CaptureMargin pair_margin{304,256};
struct PairFocus { int width{}, height{}; };
struct PairStats {
  int red_candidates{}, blue_searches{}, blue_matches{}, outside_focus{};
  double red_ms{}, blue_ms{};
  int arc_side{}, arc_rays{};
  double arc_ms{};
};
// One interpreter per process, constructed and called on the capture thread.
class PairDetector {
 public:
  PairDetector();
  ~PairDetector();
  void reset_history();
  void calibration_start(const std::string& folder);
  void calibration_sample(const Frame&,double ready,double read,const SyncFrame&);
  std::array<float,8> calibration_finish();
  void calibration_cancel();
  PairDetector(const PairDetector&) = delete;
  PairDetector& operator=(const PairDetector&) = delete;
  std::vector<Detection> infer(const Frame& frame, int screen_height,
                               float red, float blue, double& elapsed_ms, PairFocus focus,
                               PairStats* stats=nullptr);
 private:
  struct State;
  std::unique_ptr<State> state_;
};
}
