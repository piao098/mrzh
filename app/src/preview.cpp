#include "preview.hpp"
#include <stdexcept>
#include <string>
namespace mrzh {
PreviewWindow::PreviewWindow(int width,int height){
  const wchar_t* name=L"MrzhPreviewWindow"; WNDCLASSW cls{}; cls.lpfnWndProc=window_proc; cls.hInstance=GetModuleHandleW(nullptr); cls.lpszClassName=name; cls.hCursor=LoadCursor(nullptr,IDC_ARROW); RegisterClassW(&cls);
  RECT rect{0,0,width,height};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
  window_=CreateWindowExW(0,name,L"MRZH C++ preview - Esc to stop",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,cls.hInstance,this);
  if(!window_) throw std::runtime_error("preview window creation failed");
}
PreviewWindow::~PreviewWindow(){if(window_&&IsWindow(window_))DestroyWindow(window_);}
LRESULT CALLBACK PreviewWindow::window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){
  auto* self=reinterpret_cast<PreviewWindow*>(GetWindowLongPtrW(window,GWLP_USERDATA));
  if(message==WM_NCCREATE){self=static_cast<PreviewWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
  if(self&&message==WM_PAINT){PAINTSTRUCT ps{};HDC dc=BeginPaint(window,&ps);self->paint(dc);EndPaint(window,&ps);return 0;}
  if(self&&(message==WM_CLOSE||message==WM_DESTROY)){self->open_=false;if(message==WM_CLOSE)DestroyWindow(window);return 0;}
  return DefWindowProcW(window,message,wparam,lparam);
}
bool PreviewWindow::pump(){MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}if(GetAsyncKeyState(VK_ESCAPE)&0x8000)open_=false;return open_;}
void PreviewWindow::update(const Frame& frame,const std::vector<Detection>& detections,const std::optional<Detection>& target,const std::optional<std::array<float,2>>& predicted,float cx,float cy){frame_=frame;detections_=detections;target_=target;predicted_=predicted;control_x_=cx;control_y_=cy;InvalidateRect(window_,nullptr,FALSE);}
void PreviewWindow::paint(HDC dc){
  if(frame_.bgra.empty())return;BITMAPINFO bitmap{};bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bitmap.bmiHeader.biWidth=frame_.width;bitmap.bmiHeader.biHeight=-frame_.height;bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biCompression=BI_RGB;
  StretchDIBits(dc,0,0,frame_.width,frame_.height,0,0,frame_.width,frame_.height,frame_.bgra.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);SetBkMode(dc,TRANSPARENT);
  for(const auto& item:detections_){HPEN pen=CreatePen(PS_SOLID,2,item.class_id==0?RGB(0,255,0):RGB(0,170,255));auto old=SelectObject(dc,pen);SelectObject(dc,GetStockObject(HOLLOW_BRUSH));Rectangle(dc,static_cast<int>(item.x1),static_cast<int>(item.y1),static_cast<int>(item.x2),static_cast<int>(item.y2));SelectObject(dc,old);DeleteObject(pen);}
  if(target_){HBRUSH brush=CreateSolidBrush(RGB(255,0,0));auto old=SelectObject(dc,brush);Ellipse(dc,static_cast<int>(target_->center_x())-4,static_cast<int>(target_->center_y())-4,static_cast<int>(target_->center_x())+4,static_cast<int>(target_->center_y())+4);SelectObject(dc,old);DeleteObject(brush);}
  if(predicted_)Ellipse(dc,static_cast<int>((*predicted_)[0])-5,static_cast<int>((*predicted_)[1])-5,static_cast<int>((*predicted_)[0])+5,static_cast<int>((*predicted_)[1])+5);
  const std::wstring text=L"PD simulation: "+std::to_wstring(control_x_)+L", "+std::to_wstring(control_y_);SetTextColor(dc,RGB(255,255,255));TextOutW(dc,10,10,text.c_str(),static_cast<int>(text.size()));
}
}
