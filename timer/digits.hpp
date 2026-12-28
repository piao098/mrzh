#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <windows.h>
#include <objidl.h>
namespace Gdiplus {
using std::min;
using std::max;
}
#include <gdiplus.h>

namespace timer {
class GraphicsSession {
 public:
  GraphicsSession() {
    Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&token_, &input, nullptr);
  }
  ~GraphicsSession() { if (token_) Gdiplus::GdiplusShutdown(token_); }
  bool valid() const { return token_ != 0; }
 private:
  ULONG_PTR token_{};
};

class Digits {
 public:
  explicit Digits(int font_px) : font_(font_px), size_{font_px * 3, font_px * 2} {
    // No game or screen DC: draw into our own transparent, premultiplied BGRA bitmap.
    dc_ = CreateCompatibleDC(nullptr);
    if (!dc_) return;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size_.cx;
    info.bmiHeader.biHeight = -size_.cy;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    bitmap_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &pixels_, nullptr, 0);
    if (!bitmap_) return;
    old_ = SelectObject(dc_, bitmap_);
    if (!old_) return;
    window_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
                                WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                              L"STATIC", L"", WS_POPUP, 0, 0, size_.cx, size_.cy,
                              nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  }
  Digits(const Digits&) = delete;
  Digits& operator=(const Digits&) = delete;
  ~Digits() {
    if (window_) DestroyWindow(window_);
    if (old_) SelectObject(dc_, old_);
    if (bitmap_) DeleteObject(bitmap_);
    if (dc_) DeleteDC(dc_);
  }
  HWND handle() const { return window_; }
  const std::uint32_t* pixels() const { return static_cast<const std::uint32_t*>(pixels_); }
  SIZE size() const { return size_; }

  bool draw(int value) {
    using namespace Gdiplus;
    Bitmap image(size_.cx, size_.cy, size_.cx * 4, PixelFormat32bppPARGB,
                 static_cast<BYTE*>(pixels_));
    Graphics g(&image);
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    const std::wstring label = std::to_wstring(value);
    FontFamily family(L"Segoe UI");
    GraphicsPath path;
    if (path.AddString(label.c_str(), -1, &family, FontStyleBold, static_cast<REAL>(font_),
                       PointF(0, 0), StringFormat::GenericTypographic()) != Ok) return false;
    RectF box;
    path.GetBounds(&box);
    Matrix shift;
    shift.Translate((size_.cx - box.Width) / 2 - box.X, (size_.cy - box.Height) / 2 - box.Y);
    path.Transform(&shift);
    Pen outline(Color(240, 8, 8, 8), std::max(2.f, font_ * 0.085f));
    outline.SetLineJoin(LineJoinRound);
    SolidBrush white(Color(255, 255, 255, 255));
    return g.DrawPath(&outline, &path) == Ok && g.FillPath(&white, &path) == Ok;
  }

  bool show(int value, POINT center) {
    if (!value) {
      if (shown_) ShowWindow(window_, SW_HIDE);
      shown_ = 0;
      return true;
    }
    POINT origin{center.x - size_.cx / 2, center.y - size_.cy / 2};
    if (value != shown_) {
      if (!draw(value)) return false;
      POINT source{};
      BLENDFUNCTION alpha{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
      if (!UpdateLayeredWindow(window_, nullptr, &origin, &size_, dc_, &source,
                               0, &alpha, ULW_ALPHA)) return false;
      shown_ = value;
    }
    return SetWindowPos(window_, HWND_TOPMOST, origin.x, origin.y, 0, 0,
                        SWP_NOACTIVATE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER) != FALSE;
  }

 private:
  int font_, shown_{};
  SIZE size_;
  HDC dc_{};
  HBITMAP bitmap_{};
  void* pixels_{};
  HGDIOBJ old_{};
  HWND window_{};
};
}
