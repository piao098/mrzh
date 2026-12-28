#include "countdown.hpp"
#include "settings.hpp"
#include "digits.hpp"
#include <fstream>

namespace {
using namespace std::chrono_literals;
using Clock = timer::Countdown::Clock;

int run(const timer::Settings& settings, HANDLE stop) {
  timer::GraphicsSession graphics;
  if (!graphics.valid()) return 2;
  timer::Digits digits(settings.font);
  if (!digits.handle()) return 3;
  timer::Countdown countdown(settings.duration);
  int previous = 0;
  auto refresh = Clock::time_point::min();
  for (;;) {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) return 0;
      DispatchMessageW(&msg);
    }
    const auto now = Clock::now();
    const int remaining = countdown.update(now, (GetAsyncKeyState('Q') & 0x8000) != 0);
    if (remaining != previous || (remaining && now >= refresh)) {
      const auto center = settings.center(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
      if (!digits.show(remaining, center)) return 4;
      previous = remaining;
      refresh = now + 250ms;
    }
    const DWORD result = MsgWaitForMultipleObjectsEx(1, &stop, 8, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    if (result == WAIT_OBJECT_0) return 0;
    if (result == WAIT_FAILED) return 5;
  }
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  wchar_t path[32768]{};
  if (!GetModuleFileNameW(nullptr, path, 32768)) return 1;
  const auto folder = std::filesystem::path(path).parent_path();
  const auto settings = timer::Settings::read(folder / L"QTimer.ini");
  if (std::wstring_view(args) == L"--check") {
    // Exercise the deployed renderer without sampling keys or showing a window.
    timer::GraphicsSession graphics;
    if (!graphics.valid()) return 2;
    timer::Digits digits(settings.font);
    const auto seconds = std::chrono::ceil<std::chrono::seconds>(settings.duration).count();
    return digits.handle() && digits.draw(static_cast<int>(seconds)) ? 0 : 3;
  }
  HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, L"Local\\MRZH.QTimer.Stop");
  if (!stop) return 1;
  const int result = GetLastError() == ERROR_ALREADY_EXISTS ? (SetEvent(stop) ? 0 : 1)
                                                         : run(settings, stop);
  CloseHandle(stop);
  if (result) {
    std::ofstream(folder / L"QTimer.log", std::ios::app) << "timer error=" << result << '\n';
  }
  return result;
}
