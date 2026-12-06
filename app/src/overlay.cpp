#include "overlay.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace mrzh {
namespace {
constexpr COLORREF kTransparent=RGB(0,0,0);
}

OverlayWindow::OverlayWindow(int x,int y,int width,int height):width_(width),height_(height){
  const wchar_t* name=L"MrzhOverlayWindow";
  WNDCLASSW cls{};cls.lpfnWndProc=window_proc;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=name;cls.hCursor=LoadCursor(nullptr,IDC_ARROW);cls.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
  RegisterClassW(&cls);
  window_=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,name,L"MRZH 识别悬浮层",WS_POPUP,x,y,width_,height_,nullptr,nullptr,cls.hInstance,this);
  if(!window_){unavailable_reason_=L"悬浮窗口创建失败";return;}
  if(!SetLayeredWindowAttributes(window_,kTransparent,0,LWA_COLORKEY)){unavailable_reason_=L"透明悬浮层初始化失败";DestroyWindow(window_);window_=nullptr;return;}
  if(!SetWindowDisplayAffinity(window_,WDA_EXCLUDEFROMCAPTURE)){
    unavailable_reason_=L"系统无法将悬浮层排除在画面捕捉之外";
    DestroyWindow(window_);window_=nullptr;return;
  }
  available_=true;
}

OverlayWindow::~OverlayWindow(){if(window_&&IsWindow(window_))DestroyWindow(window_);}

void OverlayWindow::set_enabled(bool enabled){
  const bool next=available_&&enabled;if(next==enabled_)return;enabled_=next;
  if(!window_)return;
  if(enabled_){SetWindowPos(window_,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);InvalidateRect(window_,nullptr,TRUE);}
  else ShowWindow(window_,SW_HIDE);
}

void OverlayWindow::reposition(int x,int y,int width,int height){
  width_=width;height_=height;
  if(window_)SetWindowPos(window_,HWND_TOPMOST,x,y,width_,height_,SWP_NOACTIVATE|(enabled_?SWP_SHOWWINDOW:0));
}

void OverlayWindow::update(const std::vector<Detection>& detections,const std::optional<Detection>& target,const std::optional<std::array<float,2>>& predicted,bool aim_enabled,float control_x,float control_y,float response_x,float response_y,int sent_x,int sent_y,double inference_ms){
  detections_=detections;target_=target;predicted_=predicted;aim_enabled_=aim_enabled;control_x_=control_x;control_y_=control_y;response_x_=response_x;response_y_=response_y;sent_x_=sent_x;sent_y_=sent_y;inference_ms_=inference_ms;
  if(enabled_&&window_)InvalidateRect(window_,nullptr,TRUE);
}

LRESULT CALLBACK OverlayWindow::window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){
  auto* self=reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(window,GWLP_USERDATA));
  if(message==WM_NCCREATE){self=static_cast<OverlayWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
  if(self&&message==WM_PAINT){PAINTSTRUCT ps{};HDC dc=BeginPaint(window,&ps);self->paint(dc);EndPaint(window,&ps);return 0;}
  if(message==WM_ERASEBKGND)return 1;
  if(message==WM_NCHITTEST)return HTTRANSPARENT;
  return DefWindowProcW(window,message,wparam,lparam);
}

void OverlayWindow::paint(HDC dc){
  RECT area{0,0,width_,height_};FillRect(dc,&area,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
  SetBkMode(dc,TRANSPARENT);auto old_brush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
  for(const auto& item:detections_){
    const COLORREF color=item.class_id==0?RGB(0,255,0):RGB(0,170,255);HPEN pen=CreatePen(PS_SOLID,2,color);auto old_pen=SelectObject(dc,pen);
    Rectangle(dc,static_cast<int>(std::lround(item.x1)),static_cast<int>(std::lround(item.y1)),static_cast<int>(std::lround(item.x2)),static_cast<int>(std::lround(item.y2)));
    SelectObject(dc,old_pen);DeleteObject(pen);
    std::wostringstream label;label<<(item.class_id==0?L"头部 ":L"身体 ")<<std::fixed<<std::setprecision(2)<<item.confidence;const std::wstring text=label.str();SetTextColor(dc,color);TextOutW(dc,static_cast<int>(std::lround(item.x1)),std::max(0,static_cast<int>(std::lround(item.y1))-18),text.c_str(),static_cast<int>(text.size()));
  }
  if(target_){HPEN pen=CreatePen(PS_SOLID,3,RGB(255,60,60));auto old_pen=SelectObject(dc,pen);Rectangle(dc,static_cast<int>(std::lround(target_->x1)),static_cast<int>(std::lround(target_->y1)),static_cast<int>(std::lround(target_->x2)),static_cast<int>(std::lround(target_->y2)));SelectObject(dc,old_pen);DeleteObject(pen);}
  if(predicted_){HPEN pen=CreatePen(PS_SOLID,2,RGB(255,0,255));auto old_pen=SelectObject(dc,pen);const int x=static_cast<int>(std::lround((*predicted_)[0])),y=static_cast<int>(std::lround((*predicted_)[1]));MoveToEx(dc,x-7,y,nullptr);LineTo(dc,x+8,y);MoveToEx(dc,x,y-7,nullptr);LineTo(dc,x,y+8);SelectObject(dc,old_pen);DeleteObject(pen);}
  SelectObject(dc,old_brush);
  std::wostringstream status;status<<(aim_enabled_?L"辅瞄：开  ":L"辅瞄：关  ")<<L"目标："<<detections_.size()<<L"  控制："<<std::fixed<<std::setprecision(1)<<control_x_<<L", "<<control_y_<<L"  推理："<<inference_ms_<<L" ms";const std::wstring line=status.str();SetTextColor(dc,aim_enabled_?RGB(0,255,0):RGB(255,200,0));TextOutW(dc,8,8,line.c_str(),static_cast<int>(line.size()));
  std::wostringstream telemetry;telemetry<<L"游戏响应估计："<<std::fixed<<std::setprecision(2)<<response_x_<<L", "<<response_y_<<L" 像素/单位  实际发送："<<sent_x_<<L", "<<sent_y_;const std::wstring telemetry_line=telemetry.str();SetTextColor(dc,RGB(255,255,255));TextOutW(dc,8,27,telemetry_line.c_str(),static_cast<int>(telemetry_line.size()));
}
}
