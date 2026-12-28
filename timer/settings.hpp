#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <windows.h>

namespace timer {
struct Settings {
  std::chrono::milliseconds duration;
  int x, y, font;

  static Settings read(const std::filesystem::path& ini) {
    auto number = [&](const wchar_t* key, double fallback, double low, double high) {
      wchar_t text[64]{};
      GetPrivateProfileStringW(L"timer", key, L"", text, 64, ini.c_str());
      wchar_t* end = nullptr;
      const double v = std::wcstod(text, &end);
      return end != text && !*end && std::isfinite(v) && v >= low && v <= high ? v : fallback;
    };
    return {std::chrono::milliseconds(std::llround(number(L"seconds", 10, 0.1, 999) * 1000)),
            static_cast<int>(number(L"x_percent", 50, 0, 100)),
            static_cast<int>(number(L"y_percent", 60, 0, 100)),
            static_cast<int>(number(L"font_px", 64, 16, 200))};
  }

  POINT center(int width, int height) const {
    auto axis = [](int length, int percent, int margin) {
      margin = std::min(margin, length / 2);
      return std::clamp(MulDiv(length, percent, 100), margin, length - margin);
    };
    return {axis(width, x, font), axis(height, y, font / 2)};
  }
};
}
