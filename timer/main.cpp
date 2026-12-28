#include "countdown.hpp"
#include "settings.hpp"
#include "digits.hpp"
#include "game_lifetime.hpp"
#include <fstream>
#include <memory>
#include <shellapi.h>
#include <tlhelp32.h>

namespace {
using namespace std::chrono_literals;
using Clock = timer::Countdown::Clock;

struct HandleCloser {
  void operator()(void* handle) const { if (handle) CloseHandle(handle); }
};

HANDLE find_game_process() {
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return nullptr;
  PROCESSENTRY32W entry{sizeof(entry)};
  HANDLE process = nullptr;
  if (Process32FirstW(snapshot, &entry)) {
    do {
      if (_wcsicmp(entry.szExeFile, L"lifeafter.exe") == 0) {
        process = OpenProcess(SYNCHRONIZE, FALSE, entry.th32ProcessID);
        if (process) break;
      }
    } while (Process32NextW(snapshot, &entry));
  }
  CloseHandle(snapshot);
  return process;
}

int run(const timer::Settings& settings, HANDLE stop, HANDLE follow_game) {
  timer::GraphicsSession graphics;
  if (!graphics.valid()) return 2;
  timer::Digits digits(settings.font);
  if (!digits.handle()) return 3;
  timer::Countdown countdown(settings.duration);
  int previous = 0;
  timer::GameLifetime game;
  std::unique_ptr<void, HandleCloser> game_process(nullptr);
  auto refresh = Clock::time_point::min();
  for (;;) {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) return 0;
      DispatchMessageW(&msg);
    }
    const auto now = Clock::now();
    if (WaitForSingleObject(stop, 0) == WAIT_OBJECT_0) return 0;
    if (WaitForSingleObject(follow_game, 0) == WAIT_OBJECT_0) game.request_tracking(now);
    if (game.needs_discovery(now)) {
      game_process.reset(find_game_process());
      game.attach(game_process.get());
    }
    if (game.should_exit(now)) return 0;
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

bool start_game(const std::filesystem::path& executable, const std::filesystem::path& working) {
  SHELLEXECUTEINFOW launch{sizeof(launch)};
  launch.fMask = SEE_MASK_NOCLOSEPROCESS;
  launch.lpVerb = L"open";
  launch.lpFile = executable.c_str();
  launch.lpDirectory = working.c_str();
  launch.nShow = SW_SHOWNORMAL;
  if (!ShellExecuteExW(&launch)) return false;
  if (launch.hProcess) CloseHandle(launch.hProcess);
  return true;
}

bool game_running() {
  std::unique_ptr<void, HandleCloser> process(find_game_process());
  return static_cast<bool>(process);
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
  const bool start_game_mode = std::wstring_view(args) == L"--start-game";
  HANDLE instance = CreateMutexW(nullptr, FALSE, L"Local\\MRZH.QTimer.Instance");
  if (!instance) return 1;
  const bool already_running = GetLastError() == ERROR_ALREADY_EXISTS;
  HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, L"Local\\MRZH.QTimer.Stop");
  if (!stop) return 1;
  HANDLE follow_game = CreateEventW(nullptr, FALSE, FALSE, L"Local\\MRZH.QTimer.FollowGame");
  if (!follow_game) { CloseHandle(stop); CloseHandle(instance); return 1; }
  if (start_game_mode) {
    const bool launched = game_running() || start_game(folder / L"mingrizhihou.exe", folder);
    if (!launched) { CloseHandle(follow_game); CloseHandle(stop); CloseHandle(instance); return 8; }
    SetEvent(follow_game);
    if (already_running) {
      CloseHandle(follow_game);
      CloseHandle(stop);
      CloseHandle(instance);
      return 0;
    }
  }
  const int result = already_running ? (SetEvent(stop) ? 0 : 1) : run(settings, stop, follow_game);
  CloseHandle(follow_game);
  CloseHandle(stop);
  CloseHandle(instance);
  if (result) {
    std::ofstream(folder / L"QTimer.log", std::ios::app) << "timer error=" << result << '\n';
  }
  return result;
}
