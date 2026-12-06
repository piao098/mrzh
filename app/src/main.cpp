#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <windows.h>
#include "config.hpp"
#include "core.hpp"
#include "dxgi_capture.hpp"
#include "hotkey.hpp"
#include "mouse_output.hpp"
#include "overlay.hpp"
#include "ort_detector.hpp"
#include "preview.hpp"
namespace {
std::wstring wide(const std::string& value){if(value.empty())return {};const int size=MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0);std::wstring result(static_cast<size_t>(size),L'\0');MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),result.data(),size);return result;}
std::string utf8(const std::wstring& value){if(value.empty())return {};const int size=WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);std::string result(static_cast<size_t>(size),'\0');WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),result.data(),size,nullptr,nullptr);return result;}
mrzh::PanelSettings load_panel(const mrzh::Config& config){mrzh::PanelSettings value;value.confidence=config.get_float("model","confidence",0.45F);value.iou=config.get_float("model","iou",0.45F);value.response_ms=config.get_float("control","response_ms",15);value.pixels_per_count_x=config.get_float("control","pixels_per_count_x",0.5F);value.pixels_per_count_y=config.get_float("control","pixels_per_count_y",0.5F);value.adaptation=config.get_float("control","adaptation",0.5F);value.max_output=config.get_float("control","max_output",400);value.deadzone=config.get_float("control","deadzone",1.5F);value.output_scale=config.get_float("control","output_scale",1.0F);value.output_max_step=config.get_float("control","output_max_step",160);value.process_noise=config.get_float("tracking","process_noise",18);value.measurement_noise=config.get_float("tracking","measurement_noise",12);value.overlay_enabled=config.get_bool("display","overlay_enabled",true);value.lock_radius=config.get_float("target","lock_radius",200);value.single_target_lock=config.get_bool("target","single_target_lock",true);const auto preferred=config.get("target","preferred_class","head");value.preferred_class=preferred=="body"?1:(preferred=="nearest"?-1:0);return value;}
void save_panel(mrzh::Config& config,const mrzh::PanelSettings& value,int hotkey,const std::string& path){config.set("model","confidence",std::to_string(value.confidence));config.set("model","iou",std::to_string(value.iou));config.set("control","response_ms",std::to_string(value.response_ms));config.set("control","pixels_per_count_x",std::to_string(value.pixels_per_count_x));config.set("control","pixels_per_count_y",std::to_string(value.pixels_per_count_y));config.set("control","adaptation",std::to_string(value.adaptation));config.set("control","max_output",std::to_string(value.max_output));config.set("control","deadzone",std::to_string(value.deadzone));config.set("control","output_scale",std::to_string(value.output_scale));config.set("control","output_max_step",std::to_string(value.output_max_step));config.set("control","output_enabled","false");config.set("tracking","process_noise",std::to_string(value.process_noise));config.set("tracking","measurement_noise",std::to_string(value.measurement_noise));config.set("target","preferred_class",value.preferred_class==1?"body":(value.preferred_class<0?"nearest":"head"));config.set("target","lock_radius",std::to_string(value.lock_radius));config.set("target","single_target_lock",value.single_target_lock?"true":"false");config.set("display","overlay_enabled",value.overlay_enabled?"true":"false");config.set("hotkey","key",std::to_string(hotkey));config.save(path);}
bool same_panel(const mrzh::PanelSettings& a,const mrzh::PanelSettings& b){const auto same=[](float x,float y){return std::abs(x-y)<0.0001F;};return same(a.confidence,b.confidence)&&same(a.iou,b.iou)&&same(a.response_ms,b.response_ms)&&same(a.pixels_per_count_x,b.pixels_per_count_x)&&same(a.pixels_per_count_y,b.pixels_per_count_y)&&same(a.adaptation,b.adaptation)&&same(a.max_output,b.max_output)&&same(a.deadzone,b.deadzone)&&same(a.process_noise,b.process_noise)&&same(a.measurement_noise,b.measurement_noise)&&same(a.output_scale,b.output_scale)&&same(a.output_max_step,b.output_max_step)&&same(a.lock_radius,b.lock_radius)&&a.single_target_lock==b.single_target_lock&&a.preferred_class==b.preferred_class&&a.overlay_enabled==b.overlay_enabled;}
void save_bmp(const mrzh::Frame& frame,const std::filesystem::path& path){if(path.has_parent_path())std::filesystem::create_directories(path.parent_path());BITMAPFILEHEADER file{};BITMAPINFOHEADER info{};file.bfType=0x4D42;file.bfOffBits=sizeof(file)+sizeof(info);file.bfSize=file.bfOffBits+static_cast<DWORD>(frame.bgra.size());info.biSize=sizeof(info);info.biWidth=frame.width;info.biHeight=-frame.height;info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;info.biSizeImage=static_cast<DWORD>(frame.bgra.size());std::ofstream output(path,std::ios::binary);if(!output)throw std::runtime_error("cannot save captured frame: "+path.string());output.write(reinterpret_cast<const char*>(&file),sizeof(file));output.write(reinterpret_cast<const char*>(&info),sizeof(info));output.write(reinterpret_cast<const char*>(frame.bgra.data()),static_cast<std::streamsize>(frame.bgra.size()));}
void runtime_log(const std::string& text){try{std::filesystem::create_directories("runs");SYSTEMTIME time{};GetLocalTime(&time);std::ofstream output("runs/mrzh.log",std::ios::app);output<<time.wYear<<'-'<<time.wMonth<<'-'<<time.wDay<<' '<<time.wHour<<':'<<time.wMinute<<':'<<time.wSecond<<" | "<<text<<'\n';}catch(...){} }
}
int main(int argc,char** argv){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 bool headless=false;
 try{
  std::string config_path="configs/default.ini",dump_frame_path;int frame_limit=0;bool force_cpu=false,test_capture_recovery=false;
  for(int i=1;i<argc;++i){const std::string arg=argv[i];if(arg=="--config"&&i+1<argc)config_path=argv[++i];else if(arg=="--frames"&&i+1<argc)frame_limit=std::stoi(argv[++i]);else if(arg=="--dump-frame"&&i+1<argc)dump_frame_path=argv[++i];else if(arg=="--test-capture-recovery")test_capture_recovery=true;else if(arg=="--headless")headless=true;else if(arg=="--cpu")force_cpu=true;}
  mrzh::Config config(config_path);std::filesystem::path model=config.get("model","path","models/mrzh-fix.onnx");if(model.is_relative())model=std::filesystem::absolute(model);
  const int width=config.get_int("capture","width",640),height=config.get_int("capture","height",640);
  mrzh::DxgiCapture capture(config.get_int("capture","output_index",0),width,height);
  if(test_capture_recovery){std::string recovery_error;if(!capture.recover(recovery_error))throw std::runtime_error("capture recovery self-test failed: "+recovery_error);}
  mrzh::OrtDetector detector(model.wstring(),config.get_int("model","input_size",320),config.get_float("model","confidence",0.45F),config.get_float("model","iou",0.45F),config.get_bool("model","use_cuda",true)&&!force_cpu);
  mrzh::PanelSettings active=load_panel(config);
  mrzh::ResponseController controller_x(active.response_ms,active.pixels_per_count_x,active.adaptation,active.max_output,active.deadzone,active.output_scale),controller_y(active.response_ms,active.pixels_per_count_y,active.adaptation,active.max_output,active.deadzone,active.output_scale);
  mrzh::KalmanTracker tracker(active.process_noise,active.measurement_noise);mrzh::TargetLock target_lock;
  const int configured_hotkey=config.get_int("hotkey","key",VK_F8);mrzh::Hotkey hotkey(configured_hotkey==VK_F12?VK_F8:configured_hotkey,false);
  mrzh::MouseOutput mouse_output;mrzh::ToggleLatch emergency_stop;
  mrzh::PanelSettings saved=active;int saved_hotkey=hotkey.key();
  std::unique_ptr<mrzh::PreviewWindow> preview;std::unique_ptr<mrzh::OverlayWindow> overlay;
  if(!headless&&config.get_bool("display","preview",true)){
   constexpr int panel_reserve=400,minimum_preview=240,edge_margin=8;const int left_space=capture.capture_left()-capture.desktop_left(),right_space=capture.desktop_right()-capture.capture_right();const bool place_left=left_space>=right_space;const int side_space=place_left?left_space:right_space;
   const int preview_width=side_space>=panel_reserve+minimum_preview?std::min(width,side_space-panel_reserve):width;const int preview_height=std::max(1,static_cast<int>(std::lround(static_cast<double>(height)*preview_width/width)));const int window_x=place_left?capture.desktop_left()+edge_margin:capture.capture_right()+edge_margin;
    preview=std::make_unique<mrzh::PreviewWindow>(preview_width,preview_height,window_x,capture.desktop_top()+edge_margin,active);
    overlay=std::make_unique<mrzh::OverlayWindow>(capture.capture_left(),capture.capture_top(),capture.capture_width(),capture.capture_height());
    if(!overlay->available()){preview->set_overlay_available(false,overlay->unavailable_reason());active.overlay_enabled=false;}else overlay->set_enabled(active.overlay_enabled);
  }
  if(preview)preview->set_hotkey_status(hotkey.enabled(),mrzh::Hotkey::name(hotkey.key()),false);
  mouse_output.configure(1.0F,active.output_max_step);
  std::cout<<"provider="<<detector.provider()<<" model="<<model.string()<<" output_enabled=false\n"<<"capture="<<capture.description()<<'\n'<<"overlay="<<(overlay?(overlay->available()?"available_capture_excluded":"unavailable"):"disabled_headless")<<'\n';
  runtime_log("started; "+capture.description());
  auto previous=std::chrono::steady_clock::now();int frames=0;bool frame_dumped=false;
  while(frame_limit<=0||frames<frame_limit){
   if(preview&&!preview->pump()){runtime_log("normal exit requested: "+utf8(preview->close_reason()));break;}
   if(emergency_stop.update((GetAsyncKeyState(VK_F12)&0x8000)!=0)){hotkey.set_enabled(false);mouse_output.reset();tracker.reset();target_lock.reset();controller_x.reset();controller_y.reset();if(preview)preview->set_output_armed(false);MessageBeep(MB_ICONHAND);}
   if(preview&&preview->consume_bind_request())hotkey.begin_capture();
   if(hotkey.capturing())hotkey.poll_capture();else if(hotkey.poll_toggle()){tracker.reset();target_lock.reset();controller_x.reset();controller_y.reset();mouse_output.reset();if(hotkey.enabled())MessageBeep(MB_ICONASTERISK);}
   if(preview){preview->set_hotkey_status(hotkey.enabled(),mrzh::Hotkey::name(hotkey.key()),hotkey.capturing());active=preview->settings();detector.set_thresholds(active.confidence,active.iou);controller_x.configure(active.response_ms,active.pixels_per_count_x,active.adaptation,active.max_output,active.deadzone,active.output_scale);controller_y.configure(active.response_ms,active.pixels_per_count_y,active.adaptation,active.max_output,active.deadzone,active.output_scale);tracker.configure(active.process_noise,active.measurement_noise);mouse_output.configure(1.0F,active.output_max_step);if(overlay)overlay->set_enabled(active.overlay_enabled);if(preview->consume_reset_request()){tracker.reset();target_lock.reset();controller_x.reset();controller_y.reset();mouse_output.reset();}if(preview->consume_save_request()){save_panel(config,active,hotkey.key(),config_path);saved=active;saved_hotkey=hotkey.key();}}
   mrzh::Frame frame;std::string error;const auto capture_result=capture.grab(frame,config.get_int("capture","timeout_ms",100),error);
   if(capture_result==mrzh::CaptureResult::timeout)continue;
   if(capture_result==mrzh::CaptureResult::recoverable_error){hotkey.set_enabled(false);mouse_output.reset();tracker.reset();target_lock.reset();controller_x.reset();controller_y.reset();if(preview){preview->set_output_armed(false);preview->set_output_status(L"画面采集中断，正在自动恢复",true);}runtime_log(error);Sleep(250);std::string recovery_error;if(capture.recover(recovery_error)){if(overlay)overlay->reposition(capture.capture_left(),capture.capture_top(),capture.capture_width(),capture.capture_height());runtime_log("DXGI capture recovered; "+capture.description());}else runtime_log("DXGI recovery retry failed: "+recovery_error);continue;}
   if(capture_result==mrzh::CaptureResult::fatal_error)throw std::runtime_error(error);
   if(!dump_frame_path.empty()&&!frame_dumped){save_bmp(frame,dump_frame_path);frame_dumped=true;std::cout<<"captured_frame="<<std::filesystem::absolute(dump_frame_path).string()<<'\n';}
   const auto now=std::chrono::steady_clock::now();const float dt=std::chrono::duration<float>(now-previous).count();previous=now;double inference_ms=0;auto detections=detector.infer(frame,inference_ms);
   auto target=target_lock.select(detections,frame.width*0.5F,frame.height*0.5F,active.preferred_class,active.single_target_lock,active.lock_radius);std::optional<std::array<float,2>> predicted;float control_x=0,control_y=0;const auto previous_delta=mouse_output.last_delta();
   if(hotkey.enabled()&&target){predicted=tracker.update(target->center_x(),target->center_y(),dt);control_x=controller_x.step(target->center_x()-frame.width*0.5F,dt,previous_delta[0]);control_y=controller_y.step(target->center_y()-frame.height*0.5F,dt,previous_delta[1]);}else if(!target){tracker.reset();controller_x.reset();controller_y.reset();}
   const bool output_armed=preview&&preview->output_armed();mrzh::MouseMoveResult move_result=mrzh::MouseMoveResult::idle;
   if(output_armed&&hotkey.enabled()&&target)move_result=mouse_output.move(control_x,control_y);else mouse_output.reset();
   if(preview){if(!output_armed)preview->set_output_status(L"实际输出：关（F12 紧急停止）",true);else if(!hotkey.enabled())preview->set_output_status(L"实际输出：就绪，等待开启辅瞄",false);else if(!target)preview->set_output_status(L"实际输出：就绪，等待识别目标",false);else if(move_result==mrzh::MouseMoveResult::send_failed)preview->set_output_status(L"实际输出：发送失败",true);else preview->set_output_status(L"实际输出：工作中（F12 紧急停止）",false);}
   ++frames;const int print_every=config.get_int("display","print_every",30);if(frames==1||frames%print_every==0)std::cout<<"frame="<<frames<<" aim="<<(hotkey.enabled()?"on":"off")<<" detections="<<detections.size()<<" inference_ms="<<inference_ms<<" control="<<control_x<<','<<control_y<<" response_estimate="<<controller_x.estimated_pixels_per_count()<<','<<controller_y.estimated_pixels_per_count()<<'\n';
   if(preview)preview->update(frame,detections,target,predicted,control_x,control_y,inference_ms,detector.provider());
   if(overlay){const auto sent=mouse_output.last_delta();overlay->update(detections,target,predicted,hotkey.enabled(),control_x,control_y,controller_x.estimated_pixels_per_count(),controller_y.estimated_pixels_per_count(),sent[0],sent[1],inference_ms);}
  }
  if(preview){active=preview->settings();if(!same_panel(active,saved)||hotkey.key()!=saved_hotkey)save_panel(config,active,hotkey.key(),config_path);}
  runtime_log("stopped normally after "+std::to_string(frames)+" frames");std::cout<<"completed_frames="<<frames<<'\n';return 0;
 }catch(const std::exception& e){runtime_log(std::string("fatal: ")+e.what());std::cerr<<"fatal: "<<e.what()<<'\n';if(!headless)MessageBoxW(nullptr,wide(std::string("程序遇到错误，详情已写入 runs\\mrzh.log：\n")+e.what()).c_str(),L"MRZH 运行错误",MB_OK|MB_ICONERROR);return 1;}
}
