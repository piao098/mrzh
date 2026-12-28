#include "countdown.hpp"
#include "settings.hpp"
#include "digits.hpp"
#include <iostream>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "Failed line " << __LINE__ << ": " #expr "\n"; return 1; } } while (false)

int main() {
  using namespace std::chrono_literals;
  timer::Countdown cd(2500ms);
  const timer::Countdown::Clock::time_point start{};
  CHECK(cd.update(start, true) == 0);
  CHECK(cd.update(start + 1ms, false) == 0);
  CHECK(cd.update(start + 10ms, true) == 3);
  CHECK(cd.update(start + 510ms, false) == 2);
  CHECK(cd.update(start + 1100ms, true) == 2);
  CHECK(cd.update(start + 2509ms, true) == 1);
  CHECK(cd.update(start + 2510ms, true) == 0);
  CHECK(cd.update(start + 10s, true) == 0);
  CHECK(cd.update(start + 11s, false) == 0);
  CHECK(cd.update(start + 12s, true) == 3);
  CHECK(cd.update(start + 20s, false) == 0);
  const timer::Settings settings{10s, 50, 60, 64};
  const POINT pos = settings.center(2560, 1440);
  CHECK(pos.x == 1280 && pos.y == 864);
  std::cout << "Q: simulated press, hold, repeat, expiry, rearm, delayed frame and position passed\n";

  timer::GraphicsSession graphics;
  CHECK(graphics.valid());
  timer::Digits digits(settings.font);
  const HWND window = digits.handle();
  CHECK(window && !IsWindowVisible(window));
  const auto style = GetWindowLongPtrW(window, GWL_EXSTYLE);
  constexpr DWORD flags = WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW;
  CHECK((style & flags) == flags);
  const POINT outside{GetSystemMetrics(SM_XVIRTUALSCREEN) - 600, 0};
  for (int n : {999, 10, 1}) {
    CHECK(digits.show(n, outside));
    CHECK(IsWindowVisible(window));
    const auto area = digits.size().cx * digits.size().cy;
    const auto p = digits.pixels();
    CHECK(std::count(p, p + area, 0u) > area / 2);
    CHECK(std::count(p, p + area, 0xffffffffu) > 100);
    RECT bounds{};
    CHECK(GetWindowRect(window, &bounds) && bounds.right < GetSystemMetrics(SM_XVIRTUALSCREEN));
  }
  std::cout << "Q: transparent background, opaque digits, offscreen placement and click-through styles passed\n";
  CHECK(SetWindowPos(window, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE));
  CHECK(digits.show(1, outside));
  const bool restored = (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
  CHECK(digits.show(0, outside) && !IsWindowVisible(window));
  CHECK(restored);
  std::cout << "Q: topmost recovery and hide at zero passed\n";
}
