#include "countdown.hpp"
#include "settings.hpp"
#include "digits.hpp"
#include "game_lifetime.hpp"
#include <iostream>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "Failed line " << __LINE__ << ": " #expr "\n"; return 1; } } while (false)

int main() {
  using namespace std::chrono_literals;
  {
    using Lifetime = timer::GameLifetime;
    const auto start = Lifetime::Clock::now();
    Lifetime standalone;
    CHECK(!standalone.needs_discovery(start));
    CHECK(!standalone.should_exit(start + 3min));

    Lifetime tracked;
    tracked.request_tracking(start);
    CHECK(tracked.needs_discovery(start));
    CHECK(!tracked.needs_discovery(start + 100ms));
    CHECK(tracked.needs_discovery(start + 250ms));
    CHECK(!tracked.should_exit(start + 119s));
    CHECK(tracked.should_exit(start + 120s));

    HANDLE simulated_process = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(simulated_process);
    Lifetime attached;
    attached.request_tracking(start);
    attached.attach(simulated_process);
    CHECK(!attached.needs_discovery(start + 1s));
    CHECK(!attached.should_exit(start + 1s));
    CHECK(SetEvent(simulated_process));
    CHECK(attached.should_exit(start + 1s));
    CloseHandle(simulated_process);
    std::cout << "Q: standalone, discovery interval, startup timeout and game-exit tracking passed\n";
  }
  timer::Countdown cd(2500ms);
  const timer::Countdown::Clock::time_point start{};
  CHECK(cd.update(start, true) == 0);
  CHECK(cd.update(start + 1ms, false) == 0);
  CHECK(cd.update(start + 10ms, true) == 3);
  CHECK(cd.update(start + 510ms, false) == 2);
  CHECK(cd.update(start + 1100ms, true) == 3);
  CHECK(cd.update(start + 2510ms, true) == 2);
  CHECK(cd.update(start + 3599ms, true) == 1);
  CHECK(cd.update(start + 3600ms, true) == 0);
  CHECK(cd.update(start + 10s, true) == 0);
  CHECK(cd.update(start + 11s, false) == 0);
  CHECK(cd.update(start + 12s, true) == 3);
  CHECK(cd.update(start + 20s, false) == 0);
  const auto settings = timer::Settings::read(std::filesystem::absolute(L"missing-qtimer-test.ini"));
  CHECK(settings.duration == 12s);
  timer::Countdown skill(settings.duration);
  CHECK(skill.update(start, false) == 0);
  CHECK(skill.update(start + 1s, true) == 12);
  CHECK(skill.update(start + 5s, false) == 8);
  CHECK(skill.update(start + 6s, true) == 12);
  CHECK(skill.update(start + 6100ms, false) == 12);
  CHECK(skill.update(start + 6200ms, true) == 12);
  CHECK(skill.update(start + 18s, false) == 1);
  CHECK(skill.update(start + 18200ms, false) == 0);
  const POINT pos = settings.center(2560, 1440);
  CHECK(pos.x == 1280 && pos.y == 216);
  std::cout << "Q: 12 seconds from last press, hold, expiry, rearm and center (1280,216) passed\n";

  timer::GraphicsSession graphics;
  CHECK(graphics.valid());
  timer::Digits digits(settings.font);
  const HWND window = digits.handle();
  CHECK(window && !IsWindowVisible(window));
  const auto style = GetWindowLongPtrW(window, GWL_EXSTYLE);
  constexpr DWORD flags = WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW;
  CHECK((style & flags) == flags);
  const POINT outside{GetSystemMetrics(SM_XVIRTUALSCREEN) - 600, 0};
  for (int n : {999, 12, 1}) {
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
