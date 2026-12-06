#include "preview.hpp"
#include <commctrl.h>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
namespace mrzh {
namespace {
constexpr int kPanelWidth=360,kSaveButton=2001,kResetButton=2002,kClassCombo=2003,kFirstSlider=2100;
std::wstring value_text(const wchar_t* name,double value,int precision){std::wostringstream stream;stream<<name<<L": "<<std::fixed<<std::setprecision(precision)<<value;return stream.str();}
}
PreviewWindow::PreviewWindow(int width,int height,const PanelSettings& initial):preview_width_(width),preview_height_(height){
  INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_BAR_CLASSES};InitCommonControlsEx(&controls);
  const wchar_t* name=L"MrzhControlWindow";WNDCLASSW cls{};cls.lpfnWndProc=window_proc;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=name;cls.hCursor=LoadCursor(nullptr,IDC_ARROW);cls.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);RegisterClassW(&cls);
  RECT rect{0,0,width+kPanelWidth,std::max(height,680)};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
  window_=CreateWindowExW(0,name,L"MRZH Control",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,cls.hInstance,this);
  if(!window_)throw std::runtime_error("control window creation failed");
  int y=12;
  confidence_=create_slider(kFirstSlider,L"Confidence",5,95,static_cast<int>(initial.confidence*100),y);y+=52;
  iou_=create_slider(kFirstSlider+1,L"NMS IoU",5,95,static_cast<int>(initial.iou*100),y);y+=52;
  kp_x_=create_slider(kFirstSlider+2,L"Kp X",0,100,static_cast<int>(initial.kp_x*100),y);y+=52;
  kd_x_=create_slider(kFirstSlider+3,L"Kd X",0,150,static_cast<int>(initial.kd_x*100),y);y+=52;
  kp_y_=create_slider(kFirstSlider+4,L"Kp Y",0,100,static_cast<int>(initial.kp_y*100),y);y+=52;
  kd_y_=create_slider(kFirstSlider+5,L"Kd Y",0,150,static_cast<int>(initial.kd_y*100),y);y+=52;
  max_output_=create_slider(kFirstSlider+6,L"Max output",1,200,static_cast<int>(initial.max_output),y);y+=52;
  deadzone_=create_slider(kFirstSlider+7,L"Deadzone",0,100,static_cast<int>(initial.deadzone*10),y);y+=52;
  process_noise_=create_slider(kFirstSlider+8,L"Process noise",1,100,static_cast<int>(initial.process_noise),y);y+=52;
  measurement_noise_=create_slider(kFirstSlider+9,L"Measure noise",1,100,static_cast<int>(initial.measurement_noise),y);y+=54;
  const int panel_x=preview_width_+18;
  CreateWindowW(L"STATIC",L"Preferred target",WS_CHILD|WS_VISIBLE,panel_x,y,130,22,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
  class_combo_=CreateWindowW(WC_COMBOBOXW,L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,panel_x+140,y-3,165,120,window_,reinterpret_cast<HMENU>(kClassCombo),GetModuleHandleW(nullptr),nullptr);
  SendMessageW(class_combo_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Head"));SendMessageW(class_combo_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Body"));SendMessageW(class_combo_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Nearest"));SendMessageW(class_combo_,CB_SETCURSEL,initial.preferred_class<0?2:initial.preferred_class,0);y+=42;
  CreateWindowW(L"BUTTON",L"Save",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,panel_x,y,145,34,window_,reinterpret_cast<HMENU>(kSaveButton),GetModuleHandleW(nullptr),nullptr);
  CreateWindowW(L"BUTTON",L"Reset tracker",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,panel_x+160,y,145,34,window_,reinterpret_cast<HMENU>(kResetButton),GetModuleHandleW(nullptr),nullptr);
  update_labels();
}
PreviewWindow::~PreviewWindow(){if(window_&&IsWindow(window_))DestroyWindow(window_);}
HWND PreviewWindow::create_slider(int id,const wchar_t* name,int minimum,int maximum,int value,int y){const int x=preview_width_+18;CreateWindowW(L"STATIC",name,WS_CHILD|WS_VISIBLE,x,y,305,20,window_,reinterpret_cast<HMENU>(id+100),GetModuleHandleW(nullptr),nullptr);HWND slider=CreateWindowW(TRACKBAR_CLASSW,L"",WS_CHILD|WS_VISIBLE|TBS_HORZ|TBS_NOTICKS,x,y+19,305,30,window_,reinterpret_cast<HMENU>(id),GetModuleHandleW(nullptr),nullptr);SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELONG(minimum,maximum));SendMessageW(slider,TBM_SETPOS,TRUE,value);return slider;}
LRESULT CALLBACK PreviewWindow::window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){auto* self=reinterpret_cast<PreviewWindow*>(GetWindowLongPtrW(window,GWLP_USERDATA));if(message==WM_NCCREATE){self=static_cast<PreviewWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}if(self&&message==WM_PAINT){PAINTSTRUCT ps{};HDC dc=BeginPaint(window,&ps);self->paint(dc);EndPaint(window,&ps);return 0;}if(self&&message==WM_HSCROLL){self->update_labels();return 0;}if(self&&message==WM_COMMAND){const int id=LOWORD(wparam);if(id==kSaveButton)self->save_request_=true;else if(id==kResetButton)self->reset_request_=true;return 0;}if(self&&(message==WM_CLOSE||message==WM_DESTROY)){self->open_=false;if(message==WM_CLOSE)DestroyWindow(window);return 0;}return DefWindowProcW(window,message,wparam,lparam);}
bool PreviewWindow::pump(){MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}if(GetAsyncKeyState(VK_ESCAPE)&0x8000)open_=false;return open_;}
PanelSettings PreviewWindow::settings() const{PanelSettings result;result.confidence=static_cast<float>(SendMessageW(confidence_,TBM_GETPOS,0,0))/100;result.iou=static_cast<float>(SendMessageW(iou_,TBM_GETPOS,0,0))/100;result.kp_x=static_cast<float>(SendMessageW(kp_x_,TBM_GETPOS,0,0))/100;result.kd_x=static_cast<float>(SendMessageW(kd_x_,TBM_GETPOS,0,0))/100;result.kp_y=static_cast<float>(SendMessageW(kp_y_,TBM_GETPOS,0,0))/100;result.kd_y=static_cast<float>(SendMessageW(kd_y_,TBM_GETPOS,0,0))/100;result.max_output=static_cast<float>(SendMessageW(max_output_,TBM_GETPOS,0,0));result.deadzone=static_cast<float>(SendMessageW(deadzone_,TBM_GETPOS,0,0))/10;result.process_noise=static_cast<float>(SendMessageW(process_noise_,TBM_GETPOS,0,0));result.measurement_noise=static_cast<float>(SendMessageW(measurement_noise_,TBM_GETPOS,0,0));const int selection=static_cast<int>(SendMessageW(class_combo_,CB_GETCURSEL,0,0));result.preferred_class=selection==2?-1:selection;return result;}
bool PreviewWindow::consume_save_request(){const bool value=save_request_;save_request_=false;return value;}bool PreviewWindow::consume_reset_request(){const bool value=reset_request_;reset_request_=false;return value;}
void PreviewWindow::update_labels(){const PanelSettings s=settings();const std::array<std::wstring,10> labels{value_text(L"Confidence",s.confidence,2),value_text(L"NMS IoU",s.iou,2),value_text(L"Kp X",s.kp_x,2),value_text(L"Kd X",s.kd_x,2),value_text(L"Kp Y",s.kp_y,2),value_text(L"Kd Y",s.kd_y,2),value_text(L"Max output",s.max_output,0),value_text(L"Deadzone",s.deadzone,1),value_text(L"Process noise",s.process_noise,0),value_text(L"Measure noise",s.measurement_noise,0)};for(int i=0;i<10;++i)SetWindowTextW(GetDlgItem(window_,kFirstSlider+100+i),labels[i].c_str());}
void PreviewWindow::update(const Frame& frame,const std::vector<Detection>& detections,const std::optional<Detection>& target,const std::optional<std::array<float,2>>& predicted,float cx,float cy,double inference_ms,const std::string& provider){frame_=frame;detections_=detections;target_=target;predicted_=predicted;control_x_=cx;control_y_=cy;inference_ms_=inference_ms;provider_=provider;InvalidateRect(window_,nullptr,FALSE);}
void PreviewWindow::paint(HDC dc){if(frame_.bgra.empty())return;BITMAPINFO bitmap{};bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bitmap.bmiHeader.biWidth=frame_.width;bitmap.bmiHeader.biHeight=-frame_.height;bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biCompression=BI_RGB;StretchDIBits(dc,0,0,preview_width_,preview_height_,0,0,frame_.width,frame_.height,frame_.bgra.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);SetBkMode(dc,TRANSPARENT);for(const auto& item:detections_){HPEN pen=CreatePen(PS_SOLID,2,item.class_id==0?RGB(0,255,0):RGB(0,170,255));auto old=SelectObject(dc,pen);SelectObject(dc,GetStockObject(HOLLOW_BRUSH));Rectangle(dc,static_cast<int>(item.x1),static_cast<int>(item.y1),static_cast<int>(item.x2),static_cast<int>(item.y2));SelectObject(dc,old);DeleteObject(pen);}if(target_){HBRUSH brush=CreateSolidBrush(RGB(255,0,0));auto old=SelectObject(dc,brush);Ellipse(dc,static_cast<int>(target_->center_x())-4,static_cast<int>(target_->center_y())-4,static_cast<int>(target_->center_x())+4,static_cast<int>(target_->center_y())+4);SelectObject(dc,old);DeleteObject(brush);}if(predicted_)Ellipse(dc,static_cast<int>((*predicted_)[0])-5,static_cast<int>((*predicted_)[1])-5,static_cast<int>((*predicted_)[0])+5,static_cast<int>((*predicted_)[1])+5);std::wostringstream text;text<<L"PD: "<<std::fixed<<std::setprecision(1)<<control_x_<<L", "<<control_y_<<L"  infer: "<<inference_ms_<<L" ms";const std::wstring line=text.str();SetTextColor(dc,RGB(255,255,255));TextOutW(dc,10,10,line.c_str(),static_cast<int>(line.size()));}
}
