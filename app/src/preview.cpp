#include "preview.hpp"
#include "pair_marks.hpp"
#include <algorithm>
#include <commctrl.h>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
namespace mrzh {
namespace {
constexpr int kAutoCalibrate=2010,kCalibrate=2009,kPanelWidth=360,kSaveButton=2001,kResetButton=2002,kClassCombo=2003,kBindButton=2004,kOutputEnable=2005,kOverlayEnable=2006,kPathCombo=2007,kEmaEnable=2008,kFirstSlider=2100;
std::wstring value_text(const wchar_t* name,double value,int precision){std::wostringstream stream;stream<<name<<L": "<<std::fixed<<std::setprecision(precision)<<value;return stream.str();}
}
PreviewWindow::PreviewWindow(int width,int height,int window_x,int window_y,const PanelSettings& initial,bool paired):preview_width_(width),preview_height_(height),lock_radius_(initial.lock_radius),single_target_lock_(initial.single_target_lock),paired_(paired){
  INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_BAR_CLASSES};InitCommonControlsEx(&controls);
  const wchar_t* name=L"MrzhControlWindow";WNDCLASSW cls{};cls.lpfnWndProc=window_proc;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=name;cls.hCursor=LoadCursor(nullptr,IDC_ARROW);cls.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);RegisterClassW(&cls);
  RECT rect{0,0,width+kPanelWidth,std::max(height,1010)};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
  window_=CreateWindowExW(0,name,L"MRZH 辅瞄控制面板",WS_OVERLAPPEDWINDOW|WS_VISIBLE,window_x,window_y,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,cls.hInstance,this);
  if(!window_)throw std::runtime_error("control window creation failed");
  HDC window_dc=GetDC(window_);
  frame_dc_=CreateCompatibleDC(window_dc);
  BITMAPINFO info{};
  auto& header=info.bmiHeader;
  header.biSize=sizeof(header);header.biWidth=preview_width_;header.biHeight=-preview_height_;
  header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
  void* pixels=nullptr;
  frame_bitmap_=CreateDIBSection(window_dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
  if(!frame_bitmap_)frame_bitmap_=CreateCompatibleBitmap(window_dc,preview_width_,preview_height_);
  ReleaseDC(window_,window_dc);
  if(!frame_dc_||!frame_bitmap_){if(frame_bitmap_)DeleteObject(frame_bitmap_);if(frame_dc_)DeleteDC(frame_dc_);frame_bitmap_=nullptr;frame_dc_=nullptr;throw std::runtime_error("preview back buffer creation failed");}
  frame_old_bitmap_=SelectObject(frame_dc_,frame_bitmap_);SetStretchBltMode(frame_dc_,COLORONCOLOR);
  int y=12;
  confidence_=create_slider(kFirstSlider,L"识别置信度",5,95,std::lround(initial.confidence*100),y);y+=52;
  iou_=create_slider(kFirstSlider+1,L"重复框合并阈值",5,95,std::lround(initial.iou*100),y);y+=52;
  aimmy_sensitivity_=create_slider(kFirstSlider+2,L"Aimmy 灵敏度（低=快）",1,100,static_cast<int>(initial.aimmy_sensitivity*100),y);y+=52;
  mouse_jitter_=create_slider(kFirstSlider+3,L"Aimmy 随机抖动",0,15,initial.mouse_jitter,y);y+=52;
  ema_smoothing_=create_slider(kFirstSlider+4,L"EMA 平滑强度（高=快）",1,100,static_cast<int>(initial.ema_smoothing*100),y);y+=52;
  exponential_edge_boost_=create_slider(kFirstSlider+5,L"指数边缘倍率",10,1000,static_cast<int>(initial.exponential_edge_boost*10),y);y+=52;
  exponential_min_speed_=create_slider(kFirstSlider+6,L"指数近点最低速度",0,100,static_cast<int>(initial.exponential_min_speed*10),y);y+=52;
  y_rate_multiplier_=create_slider(kFirstSlider+7,L"垂直（Y）速度倍率",10,200,static_cast<int>(initial.y_rate_multiplier*100),y);y+=52;
  max_speed_=create_slider(kFirstSlider+8,L"单帧最大速度",1,600,static_cast<int>(initial.max_speed),y);y+=52;
  process_noise_=create_slider(kFirstSlider+9,L"运动预测噪声",1,100,static_cast<int>(initial.process_noise),y);y+=52;
  measurement_noise_=create_slider(kFirstSlider+10,L"检测测量噪声",1,100,static_cast<int>(initial.measurement_noise),y);y+=54;
  const int panel_x=preview_width_+18;
  ema_enable_=CreateWindowW(L"BUTTON",L"启用 EMA 平滑（降低抖动）",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,panel_x,y,305,28,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kEmaEnable)),GetModuleHandleW(nullptr),nullptr);SendMessageW(ema_enable_,BM_SETCHECK,initial.ema_enabled?BST_CHECKED:BST_UNCHECKED,0);y+=32;
  CreateWindowW(L"STATIC",L"Aimmy 移动路径",WS_CHILD|WS_VISIBLE,panel_x,y,130,22,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
  path_combo_=CreateWindowW(WC_COMBOBOXW,L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,panel_x+140,y-3,165,150,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPathCombo)),GetModuleHandleW(nullptr),nullptr);
  for(const wchar_t* label:{L"三次贝塞尔曲线",L"指数（原版）",L"线性",L"噪声曲线",L"分轴减速",L"分轴延迟补偿",L"延迟补偿＋同向限额",L"近点纠偏＋同向限额",L"近点增强＋远距限额",L"近点强追＋远距限额",L"双路速度同步"})
    SendMessageW(path_combo_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
  SendMessageW(path_combo_,CB_SETCURSEL,std::clamp(initial.movement_path,0,static_cast<int>(AimmyPath::sync)),0);y+=42;
  CreateWindowW(L"STATIC",paired_?L"红蓝骷髅配对":L"目标优先级",WS_CHILD|WS_VISIBLE,panel_x,y,130,22,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
  class_combo_=CreateWindowW(WC_COMBOBOXW,L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,panel_x+140,y-3,165,120,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kClassCombo)),GetModuleHandleW(nullptr),nullptr);
  SendMessageW(class_combo_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"头部"));SendMessageW(class_combo_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"身体"));SendMessageW(class_combo_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"最近目标"));SendMessageW(class_combo_,CB_SETCURSEL,initial.preferred_class<0?2:initial.preferred_class,0);y+=42;
  if(paired_){
    SendMessageW(class_combo_,CB_SETCURSEL,1,0);
    ShowWindow(class_combo_,SW_HIDE);
    CreateWindowW(L"STATIC",L"绿十字：推算躯干",WS_CHILD|WS_VISIBLE,panel_x+140,y-42,180,24,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
  }
  overlay_enable_=CreateWindowW(L"BUTTON",L"游戏画面悬浮识别框（无边框全屏）",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,panel_x,y,320,28,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kOverlayEnable)),GetModuleHandleW(nullptr),nullptr);SendMessageW(overlay_enable_,BM_SETCHECK,initial.overlay_enabled?BST_CHECKED:BST_UNCHECKED,0);y+=30;
  output_enable_=CreateWindowW(L"BUTTON",L"允许游戏前台真实输入（默认开启）",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,panel_x,y,305,28,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kOutputEnable)),GetModuleHandleW(nullptr),nullptr);SendMessageW(output_enable_,BM_SETCHECK,BST_CHECKED,0);y+=30;
  output_status_=CreateWindowW(L"STATIC",L"真实输入：关（F12 紧急停止）",WS_CHILD|WS_VISIBLE|SS_CENTER,panel_x,y,305,25,window_,nullptr,GetModuleHandleW(nullptr),nullptr);y+=31;
  status_=CreateWindowW(L"STATIC",L"辅瞄：已关闭",WS_CHILD|WS_VISIBLE|SS_CENTER,panel_x,y,305,42,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
  status_font_=CreateFontW(28,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  SendMessageW(status_,WM_SETFONT,reinterpret_cast<WPARAM>(status_font_),TRUE);y+=48;
  hotkey_label_=CreateWindowW(L"STATIC",L"开关键：F8",WS_CHILD|WS_VISIBLE,panel_x,y+8,145,24,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
  bind_button_=CreateWindowW(L"BUTTON",L"绑定按键",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,panel_x+160,y,145,34,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kBindButton)),GetModuleHandleW(nullptr),nullptr);y+=42;
  CreateWindowW(L"BUTTON",L"立即保存",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,panel_x,y,145,34,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kSaveButton)),GetModuleHandleW(nullptr),nullptr);
  CreateWindowW(L"BUTTON",L"重置跟踪",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,panel_x+160,y,145,34,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kResetButton)),GetModuleHandleW(nullptr),nullptr);
  if(paired_){
    y+=40;
    calibrate_=CreateWindowW(L"BUTTON",L"手动标定",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,panel_x,y,145,34,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCalibrate)),GetModuleHandleW(nullptr),nullptr);
    auto_calibrate_=CreateWindowW(L"BUTTON",L"程序标定",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,panel_x+160,y,145,34,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(kAutoCalibrate)),GetModuleHandleW(nullptr),nullptr);
    calibration_label_=CreateWindowW(L"STATIC",L"标定前关辅瞄，站定，让准星右上方\n对着清晰的窗框或墙角，避开人物",WS_CHILD|WS_VISIBLE,panel_x,y+36,325,48,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
    RAWINPUTDEVICE device{1,2,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,window_};
    raw_available_=RegisterRawInputDevices(&device,1,sizeof(device))!=FALSE;
    device.usUsage=6;
    keyboard_available_=RegisterRawInputDevices(&device,1,sizeof(device))!=FALSE;
    if(!raw_available_)calibration_status(L"未接入物理鼠标，仅估计程序输出",false);
  }
  update_labels();
}
PreviewWindow::~PreviewWindow(){if(frame_dc_&&frame_old_bitmap_)SelectObject(frame_dc_,frame_old_bitmap_);if(frame_bitmap_)DeleteObject(frame_bitmap_);if(frame_dc_)DeleteDC(frame_dc_);if(window_&&IsWindow(window_))DestroyWindow(window_);if(status_font_)DeleteObject(status_font_);}
HWND PreviewWindow::create_slider(int id,const wchar_t* name,int minimum,int maximum,int value,int y){const int x=preview_width_+18;CreateWindowW(L"STATIC",name,WS_CHILD|WS_VISIBLE,x,y,305,20,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id+100)),GetModuleHandleW(nullptr),nullptr);HWND slider=CreateWindowW(TRACKBAR_CLASSW,L"",WS_CHILD|WS_VISIBLE|TBS_HORZ|TBS_NOTICKS,x,y+19,305,30,window_,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELONG(minimum,maximum));SendMessageW(slider,TBM_SETPOS,TRUE,value);return slider;}
LRESULT CALLBACK PreviewWindow::window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){
  auto* self=reinterpret_cast<PreviewWindow*>(GetWindowLongPtrW(window,GWLP_USERDATA));
  if(message==WM_NCCREATE){
    self=static_cast<PreviewWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
    SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
  }
  if(self && message==WM_INPUT_DEVICE_CHANGE && wparam==GIDC_REMOVAL)
    self->repeat.disconnect(reinterpret_cast<HANDLE>(lparam));
  if(self && message==WM_INPUT){
    RAWINPUT raw{};UINT bytes=sizeof(raw);
    // Keyboard packets can be smaller than the RAWINPUT union.
    const auto size=GetRawInputData(reinterpret_cast<HRAWINPUT>(lparam),RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER));
    if(size!=UINT(-1) && raw.header.hDevice){
      const auto fg=GetForegroundWindow();
      const auto& m=raw.data.mouse;
      if(raw.header.dwType==RIM_TYPEKEYBOARD ||
         (raw.header.dwType==RIM_TYPEMOUSE && (m.usButtonFlags&(RI_MOUSE_BUTTON_5_DOWN|RI_MOUSE_BUTTON_5_UP))))
        self->repeat.input(raw,fg==self->repeat_game_?fg:nullptr,GetTickCount64());
      if(raw.header.dwType==RIM_TYPEMOUSE && self->input_game_ && fg==self->input_game_ &&
         !(m.usFlags&MOUSE_MOVE_ABSOLUTE) && m.ulExtraInformation!=mouse_signature && (m.lLastX||m.lLastY)){
        const DWORD lag=GetTickCount()-static_cast<DWORD>(GetMessageTime());
        if(lag<200)self->hand.record(std::chrono::steady_clock::now()-std::chrono::milliseconds(lag),{int(m.lLastX),int(m.lLastY)},true);
      }
    }
  }
  if(self&&message==WM_PAINT){PAINTSTRUCT ps{};HDC dc=BeginPaint(window,&ps);self->paint(dc);EndPaint(window,&ps);return 0;}if(self&&message==WM_HSCROLL){self->update_labels();return 0;}if(self&&message==WM_CTLCOLORSTATIC&&(reinterpret_cast<HWND>(lparam)==self->status_||reinterpret_cast<HWND>(lparam)==self->output_status_)){HDC dc=reinterpret_cast<HDC>(wparam);const bool output=reinterpret_cast<HWND>(lparam)==self->output_status_;SetTextColor(dc,output?(self->output_warning_?RGB(200,40,40):RGB(0,130,0)):(self->aim_enabled_?RGB(0,150,0):RGB(200,40,40)));SetBkColor(dc,GetSysColor(COLOR_BTNFACE));return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));}if(self&&message==WM_COMMAND){const int id=LOWORD(wparam);if(id==kPathCombo&&HIWORD(wparam)==CBN_SELCHANGE)self->update_labels();else if(id==kCalibrate||id==kAutoCalibrate)self->calibration_request_=(id==kAutoCalibrate);else if(id==kSaveButton)self->save_request_=true;else if(id==kResetButton)self->reset_request_=true;else if(id==kBindButton)self->bind_request_=true;return 0;}if(self&&message==WM_CLOSE){self->close_reason_=L"关闭按钮";self->open_=false;return 0;}if(self&&message==WM_DESTROY){self->open_=false;return 0;}return DefWindowProcW(window,message,wparam,lparam);}
void PreviewWindow::update_repeat(HWND game,int toggle,bool paused){
  repeat_game_=game && !paused && GetForegroundWindow()==game && output_armed()?game:nullptr;
  repeat.tick(GetTickCount64(),repeat_game_,toggle,[&](INPUT& event){
    return GetForegroundWindow()==game && !(GetAsyncKeyState(VK_F12)&0x8000)
           && SendInput(1,&event,sizeof(event))==1;
  });
}
void PreviewWindow::read_mouse(HWND game){
  if(input_game_!=game){hand.reset();input_game_=game;}
  MSG msg{};
  while(PeekMessageW(&msg,window_,WM_INPUT,WM_INPUT,PM_REMOVE))DispatchMessageW(&msg);
}
std::optional<bool> PreviewWindow::consume_calibration(){const auto request=calibration_request_;calibration_request_.reset();return request;}
void PreviewWindow::calibration_status(const std::wstring& status,bool running){
  SetWindowTextW(calibrate_,running?L"取消标定":L"手动标定");
  EnableWindow(auto_calibrate_,!running);
  SetWindowTextW(calibration_label_,status.c_str());
}
bool PreviewWindow::pump(){MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}return open_;}
PanelSettings PreviewWindow::settings() const{PanelSettings result;result.confidence=static_cast<float>(SendMessageW(confidence_,TBM_GETPOS,0,0))/100;result.iou=static_cast<float>(SendMessageW(iou_,TBM_GETPOS,0,0))/100;result.aimmy_sensitivity=static_cast<float>(SendMessageW(aimmy_sensitivity_,TBM_GETPOS,0,0))/100;result.mouse_jitter=static_cast<int>(SendMessageW(mouse_jitter_,TBM_GETPOS,0,0));result.ema_smoothing=static_cast<float>(SendMessageW(ema_smoothing_,TBM_GETPOS,0,0))/100;result.exponential_edge_boost=static_cast<float>(SendMessageW(exponential_edge_boost_,TBM_GETPOS,0,0))/10;result.exponential_min_speed=static_cast<float>(SendMessageW(exponential_min_speed_,TBM_GETPOS,0,0))/10;result.y_rate_multiplier=static_cast<float>(SendMessageW(y_rate_multiplier_,TBM_GETPOS,0,0))/100;result.max_speed=static_cast<float>(SendMessageW(max_speed_,TBM_GETPOS,0,0));result.ema_enabled=SendMessageW(ema_enable_,BM_GETCHECK,0,0)==BST_CHECKED;result.movement_path=static_cast<int>(SendMessageW(path_combo_,CB_GETCURSEL,0,0));result.process_noise=static_cast<float>(SendMessageW(process_noise_,TBM_GETPOS,0,0));result.measurement_noise=static_cast<float>(SendMessageW(measurement_noise_,TBM_GETPOS,0,0));const int selection=static_cast<int>(SendMessageW(class_combo_,CB_GETCURSEL,0,0));result.preferred_class=selection==2?-1:selection;result.lock_radius=lock_radius_;result.single_target_lock=single_target_lock_;result.overlay_enabled=SendMessageW(overlay_enable_,BM_GETCHECK,0,0)==BST_CHECKED;return result;}
bool PreviewWindow::consume_save_request(){const bool value=save_request_;save_request_=false;return value;}bool PreviewWindow::consume_reset_request(){const bool value=reset_request_;reset_request_=false;return value;}bool PreviewWindow::consume_bind_request(){const bool value=bind_request_;bind_request_=false;return value;}
bool PreviewWindow::output_armed() const{return SendMessageW(output_enable_,BM_GETCHECK,0,0)==BST_CHECKED;}
void PreviewWindow::set_output_armed(bool enabled){SendMessageW(output_enable_,BM_SETCHECK,enabled?BST_CHECKED:BST_UNCHECKED,0);}
void PreviewWindow::set_hotkey_status(bool enabled,const std::wstring& name,bool binding){
  if(hotkey_initialized_&&aim_enabled_==enabled&&binding_==binding&&hotkey_name_==name)return;
  hotkey_initialized_=true;aim_enabled_=enabled;binding_=binding;hotkey_name_=name;
  SetWindowTextW(status_,enabled?L"辅瞄：已开启":L"辅瞄：已关闭");
  const std::wstring label=binding?L"开关键：请按键...":L"点按切换："+name;
  SetWindowTextW(hotkey_label_,label.c_str());SetWindowTextW(bind_button_,binding?L"按 Esc 取消":L"绑定按键");
  InvalidateRect(status_,nullptr,TRUE);
}
void PreviewWindow::set_output_status(const std::wstring& text,bool warning){
  if(output_warning_==warning&&output_text_==text)return;
  output_warning_=warning;output_text_=text;
  SetWindowTextW(output_status_,text.c_str());InvalidateRect(output_status_,nullptr,TRUE);
}
void PreviewWindow::set_overlay_available(bool available,const std::wstring& reason){EnableWindow(overlay_enable_,available?TRUE:FALSE);if(!available){SendMessageW(overlay_enable_,BM_SETCHECK,BST_UNCHECKED,0);const std::wstring text=reason.empty()?L"游戏画面悬浮识别框（不可用）":L"悬浮识别框不可用："+reason;SetWindowTextW(overlay_enable_,text.c_str());}}
void PreviewWindow::update_labels(){const PanelSettings s=settings();EnableWindow(exponential_min_speed_,s.movement_path==static_cast<int>(AimmyPath::exponential));const std::array<std::wstring,11> labels{value_text(paired_?L"红骷髅匹配阈值":L"识别置信度",s.confidence,2),value_text(paired_?L"蓝骷髅匹配阈值":L"重复框合并阈值",s.iou,2),value_text(L"Aimmy 灵敏度（低=快）",s.aimmy_sensitivity,2),value_text(L"Aimmy 随机抖动",s.mouse_jitter,0),value_text(L"EMA 平滑强度（高=快）",s.ema_smoothing,2),value_text(L"指数边缘倍率",s.exponential_edge_boost,1),value_text(L"原版指数最低速度",s.exponential_min_speed,1),value_text(L"垂直（Y）速度倍率",s.y_rate_multiplier,2),value_text(L"单帧最大速度",s.max_speed,0),value_text(L"运动预测噪声",s.process_noise,0),value_text(L"检测测量噪声",s.measurement_noise,0)};for(int i=0;i<11;++i)SetWindowTextW(GetDlgItem(window_,kFirstSlider+100+i),labels[i].c_str());}
void PreviewWindow::update(const Frame& frame,const std::vector<Detection>& detections,const std::optional<Detection>& target,const std::optional<std::array<float,2>>& predicted,float cx,float cy,double inference_ms,const std::string& provider){
  if(IsIconic(window_))return;
  frame_=&frame;detections_=detections;target_=target;predicted_=predicted;
  control_x_=cx;control_y_=cy;inference_ms_=inference_ms;provider_=provider;
  RECT image{0,0,preview_width_,preview_height_};
  InvalidateRect(window_,&image,FALSE);
}
void PreviewWindow::paint(HDC dc){
  RECT area{0,0,preview_width_,preview_height_};FillRect(frame_dc_,&area,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
  if(frame_&&!frame_->bgra.empty()){
    BITMAPV4HEADER bitmap{};bitmap.bV4Size=sizeof(bitmap);bitmap.bV4Width=frame_->width;bitmap.bV4Height=-frame_->height;bitmap.bV4Planes=1;bitmap.bV4BitCount=32;bitmap.bV4V4Compression=BI_BITFIELDS;bitmap.bV4RedMask=0x00FF0000;bitmap.bV4GreenMask=0x0000FF00;bitmap.bV4BlueMask=0x000000FF;bitmap.bV4AlphaMask=0xFF000000;bitmap.bV4CSType=LCS_sRGB;
    StretchDIBits(frame_dc_,0,0,preview_width_,preview_height_,0,0,frame_->width,frame_->height,frame_->bgra.data(),reinterpret_cast<BITMAPINFO*>(&bitmap),DIB_RGB_COLORS,SRCCOPY);
    const float sx=static_cast<float>(preview_width_)/frame_->width,sy=static_cast<float>(preview_height_)/frame_->height;
    SetBkMode(frame_dc_,TRANSPARENT);auto old_brush=SelectObject(frame_dc_,GetStockObject(HOLLOW_BRUSH));
    for(const auto& item:detections_){
      if(item.badges){draw_pair(frame_dc_,item,sx,sy);continue;}
      HPEN pen=CreatePen(PS_SOLID,2,item.class_id==0?RGB(0,255,0):RGB(0,170,255));auto old_pen=SelectObject(frame_dc_,pen);Rectangle(frame_dc_,static_cast<int>(std::lround(item.x1*sx)),static_cast<int>(std::lround(item.y1*sy)),static_cast<int>(std::lround(item.x2*sx)),static_cast<int>(std::lround(item.y2*sy)));SelectObject(frame_dc_,old_pen);DeleteObject(pen);}
    if(target_){HBRUSH brush=CreateSolidBrush(RGB(255,0,0));auto previous=SelectObject(frame_dc_,brush);const int x=static_cast<int>(std::lround(target_->center_x()*sx)),y=static_cast<int>(std::lround(target_->center_y()*sy));Ellipse(frame_dc_,x-4,y-4,x+4,y+4);SelectObject(frame_dc_,previous);DeleteObject(brush);}
    if(predicted_){const int x=static_cast<int>(std::lround((*predicted_)[0]*sx)),y=static_cast<int>(std::lround((*predicted_)[1]*sy));Ellipse(frame_dc_,x-5,y-5,x+5,y+5);}
    SelectObject(frame_dc_,old_brush);
    std::wostringstream text;text<<(aim_enabled_?L"辅瞄：已开启  ":L"辅瞄：已关闭  ")<<L"控制输出："<<std::fixed<<std::setprecision(1)<<control_x_<<L", "<<control_y_<<L"  推理："<<inference_ms_<<L" 毫秒";const std::wstring line=text.str();SetBkMode(frame_dc_,OPAQUE);SetBkColor(frame_dc_,RGB(0,0,0));SetTextColor(frame_dc_,aim_enabled_?RGB(0,255,0):RGB(255,90,90));TextOutW(frame_dc_,10,10,line.c_str(),static_cast<int>(line.size()));
  }
  BitBlt(dc,0,0,preview_width_,preview_height_,frame_dc_,0,0,SRCCOPY);
}
}
