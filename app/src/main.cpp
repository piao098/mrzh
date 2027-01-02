#include <chrono>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <windows.h>
#include <mmsystem.h>
#include "config.hpp"
#include "core.hpp"
#include "dxgi_capture.hpp"
#include "hotkey.hpp"
#include "mouse_output.hpp"
#include "overlay.hpp"
#include "ort_detector.hpp"
#include "pair_detector.hpp"
#include "preview.hpp"
#include "trace.hpp"
#include "calibration.hpp"
namespace {
std::wstring wide(const std::string& value){if(value.empty())return {};const int size=MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0);std::wstring result(static_cast<size_t>(size),L'\0');MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),result.data(),size);return result;}
std::string utf8(const std::wstring& value){if(value.empty())return {};const int size=WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);std::string result(static_cast<size_t>(size),'\0');WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),result.data(),size,nullptr,nullptr);return result;}
constexpr std::array<const char*,11> path_names{"cubic_bezier","exponential","linear","perlin_noise","axis_exponential","feedback","budget","fine","close_range","rapid","sync"};
int movement_path_id(const std::string& value){
 for(int i=0;i<static_cast<int>(path_names.size());++i)if(value==path_names[i])return i;
 return 0;
}
mrzh::AimmyPath movement_path(int value){return static_cast<mrzh::AimmyPath>(std::clamp(value,0,static_cast<int>(path_names.size())-1));}
std::string movement_path_name(int value){return path_names[static_cast<int>(movement_path(value))];}
mrzh::PanelSettings load_panel(const mrzh::Config& config){mrzh::PanelSettings value;value.confidence=config.get_float("model","confidence",0.45F);value.iou=config.get_float("model","iou",0.45F);value.aimmy_sensitivity=config.get_float("control","aimmy_sensitivity",0.80F);value.mouse_jitter=config.get_int("control","mouse_jitter",4);value.ema_enabled=config.get_bool("control","ema_enabled",false);value.ema_smoothing=config.get_float("control","ema_smoothing",0.50F);value.exponential_edge_boost=config.get_float("control","exponential_edge_boost",8.0F);value.exponential_min_speed=config.get_float("control","exponential_min_speed",2.0F);value.y_rate_multiplier=config.get_float("control","y_rate_multiplier",1.0F);value.max_speed=config.get_float("control","max_speed",200.0F);value.movement_path=movement_path_id(config.get("control","movement_path","cubic_bezier"));value.process_noise=config.get_float("tracking","process_noise",18);value.measurement_noise=config.get_float("tracking","measurement_noise",12);value.overlay_enabled=config.get_bool("display","overlay_enabled",true);value.lock_radius=config.get_float("target","lock_radius",200);value.single_target_lock=config.get_bool("target","single_target_lock",true);const auto preferred=config.get("target","preferred_class","head");value.preferred_class=preferred=="body"?1:(preferred=="nearest"?-1:0);return value;}
void save_panel(mrzh::Config& config,const mrzh::PanelSettings& value,int hotkey,const std::string& path){config.set("model","confidence",std::to_string(value.confidence));config.set("model","iou",std::to_string(value.iou));config.set("control","aimmy_sensitivity",std::to_string(value.aimmy_sensitivity));config.set("control","mouse_jitter",std::to_string(value.mouse_jitter));config.set("control","ema_enabled",value.ema_enabled?"true":"false");config.set("control","ema_smoothing",std::to_string(value.ema_smoothing));config.set("control","exponential_edge_boost",std::to_string(value.exponential_edge_boost));config.set("control","exponential_min_speed",std::to_string(value.exponential_min_speed));config.set("control","y_rate_multiplier",std::to_string(value.y_rate_multiplier));config.set("control","max_speed",std::to_string(value.max_speed));config.set("control","movement_path",movement_path_name(value.movement_path));config.set("control","output_enabled","true");config.set("tracking","process_noise",std::to_string(value.process_noise));config.set("tracking","measurement_noise",std::to_string(value.measurement_noise));config.set("target","preferred_class",value.preferred_class==1?"body":(value.preferred_class<0?"nearest":"head"));config.set("target","lock_radius",std::to_string(value.lock_radius));config.set("target","single_target_lock",value.single_target_lock?"true":"false");config.set("display","overlay_enabled",value.overlay_enabled?"true":"false");config.set("hotkey","key",std::to_string(hotkey));config.save(path);}
 bool same_panel(const mrzh::PanelSettings& a,const mrzh::PanelSettings& b){const auto same=[](float x,float y){return std::abs(x-y)<0.0001F;};return same(a.confidence,b.confidence)&&same(a.iou,b.iou)&&same(a.aimmy_sensitivity,b.aimmy_sensitivity)&&a.mouse_jitter==b.mouse_jitter&&a.ema_enabled==b.ema_enabled&&same(a.ema_smoothing,b.ema_smoothing)&&same(a.exponential_edge_boost,b.exponential_edge_boost)&&same(a.exponential_min_speed,b.exponential_min_speed)&&same(a.y_rate_multiplier,b.y_rate_multiplier)&&same(a.max_speed,b.max_speed)&&a.movement_path==b.movement_path&&same(a.process_noise,b.process_noise)&&same(a.measurement_noise,b.measurement_noise)&&same(a.lock_radius,b.lock_radius)&&a.single_target_lock==b.single_target_lock&&a.preferred_class==b.preferred_class&&a.overlay_enabled==b.overlay_enabled;}
void save_bmp(const mrzh::Frame& frame,const std::filesystem::path& path){if(path.has_parent_path())std::filesystem::create_directories(path.parent_path());BITMAPFILEHEADER file{};BITMAPINFOHEADER info{};file.bfType=0x4D42;file.bfOffBits=sizeof(file)+sizeof(info);file.bfSize=file.bfOffBits+static_cast<DWORD>(frame.bgra.size());info.biSize=sizeof(info);info.biWidth=frame.width;info.biHeight=-frame.height;info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;info.biSizeImage=static_cast<DWORD>(frame.bgra.size());std::ofstream output(path,std::ios::binary);if(!output)throw std::runtime_error("cannot save captured frame: "+path.string());output.write(reinterpret_cast<const char*>(&file),sizeof(file));output.write(reinterpret_cast<const char*>(&info),sizeof(info));output.write(reinterpret_cast<const char*>(frame.bgra.data()),static_cast<std::streamsize>(frame.bgra.size()));}
void runtime_log(const std::string& text){try{std::filesystem::create_directories("runs");SYSTEMTIME time{};GetLocalTime(&time);std::ofstream output("runs/mrzh.log",std::ios::app);output<<time.wYear<<'-'<<time.wMonth<<'-'<<time.wDay<<' '<<time.wHour<<':'<<time.wMinute<<':'<<time.wSecond<<" | "<<text<<'\n';}catch(...){} }
void mouse_diagnostic_log(const std::string& text){try{std::filesystem::create_directories("runs");SYSTEMTIME time{};GetLocalTime(&time);std::ofstream output("runs/mouse_diag.log",std::ios::app);output<<time.wYear<<'-'<<time.wMonth<<'-'<<time.wDay<<' '<<time.wHour<<':'<<time.wMinute<<':'<<time.wSecond<<" | "<<text<<'\n';}catch(...){} }
struct MouseDiagnostic {
 int active_with_target{},active_no_detection{},active_no_lock{};
 int frames{},aim_frames{},armed_frames{},detection_frames{},target_frames{},idle_moves{};std::uint64_t queued_events{},send_events{},send_failures{},dropped_events{};long long sent_x{},sent_y{};int last_requested_x{},last_requested_y{},last_sent_x{},last_sent_y{},last_class{-1};unsigned int last_send_count{};std::uint32_t last_error{};bool pending{};float last_control_x{},last_control_y{},last_target_x{},last_target_y{},last_confidence{};mrzh::MouseOutputSnapshot previous{};
 void record(bool aim,bool armed,const std::vector<mrzh::Detection>& detections,const std::optional<mrzh::Detection>& target,float control_x,float control_y,mrzh::MouseMoveResult result,const mrzh::MouseOutput& output){
  if(aim){
   if(target)++active_with_target;
   else if(detections.empty())++active_no_detection;
   else ++active_no_lock;
  }
  ++frames;if(aim)++aim_frames;if(armed)++armed_frames;if(!detections.empty())++detection_frames;if(target){++target_frames;last_target_x=target->center_x();last_target_y=target->center_y();last_confidence=target->confidence;last_class=target->class_id;}last_control_x=control_x;last_control_y=control_y;if(result==mrzh::MouseMoveResult::idle&&armed&&aim&&target)++idle_moves;const auto current=output.snapshot();queued_events+=current.queued_count-previous.queued_count;send_events+=current.sent_count-previous.sent_count;send_failures+=current.failed_count-previous.failed_count;dropped_events+=current.dropped_count-previous.dropped_count;sent_x+=current.sent_x-previous.sent_x;sent_y+=current.sent_y-previous.sent_y;last_requested_x=current.last_requested[0];last_requested_y=current.last_requested[1];last_sent_x=current.last_sent[0];last_sent_y=current.last_sent[1];last_send_count=current.last_send_count;last_error=current.last_error;pending=current.pending;previous=current;}
 [[nodiscard]] std::string summary() const {std::ostringstream out;out<<"frames="<<frames<<" aim_frames="<<aim_frames<<" armed_frames="<<armed_frames<<" detection_frames="<<detection_frames<<" target_frames="<<target_frames<<" queued_events="<<queued_events<<" send_events="<<send_events<<" send_failures="<<send_failures<<" dropped_events="<<dropped_events<<" idle_moves="<<idle_moves<<" sent_sum="<<sent_x<<','<<sent_y<<" last_requested="<<last_requested_x<<','<<last_requested_y<<" last_sent="<<last_sent_x<<','<<last_sent_y<<" pending="<<(pending?1:0)<<" last_sendinput_return="<<last_send_count<<" last_error="<<last_error<<" control="<<last_control_x<<','<<last_control_y;if(last_class>=0)out<<" target="<<(last_class==0?"head":"body")<<','<<last_confidence<<','<<last_target_x<<','<<last_target_y;else out<<" target=none";out<<" active_with_target="<<active_with_target<<" active_no_detection="<<active_no_detection<<" active_no_lock="<<active_no_lock;return out.str();}
 void reset(const mrzh::MouseOutput& output){const auto baseline=output.snapshot();*this=MouseDiagnostic{};previous=baseline;}
};
}
int main(int argc,char** argv){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 bool headless=false;
 try{
  std::string config_path="configs/default.ini",dump_frame_path;int frame_limit=0;bool force_cpu=false,test_capture_recovery=false,test_latest_capture=false,test_latest_pipeline=false;
  for(int i=1;i<argc;++i){const std::string arg=argv[i];if(arg=="--config"&&i+1<argc)config_path=argv[++i];else if(arg=="--frames"&&i+1<argc)frame_limit=std::stoi(argv[++i]);else if(arg=="--dump-frame"&&i+1<argc)dump_frame_path=argv[++i];else if(arg=="--test-capture-recovery")test_capture_recovery=true;else if(arg=="--test-latest-capture")test_latest_capture=true;else if(arg=="--test-latest-pipeline")test_latest_pipeline=true;else if(arg=="--headless")headless=true;else if(arg=="--cpu")force_cpu=true;}
  // Hold a session-local handle for the entire interactive lifetime, including startup.
  std::unique_ptr<void,decltype(&CloseHandle)> instance(nullptr,CloseHandle);
  if(!headless){
   HANDLE handle=CreateMutexW(nullptr,FALSE,L"Local\\MRZH.InteractivePanel");
   const DWORD result=GetLastError();
   if(!handle)throw std::runtime_error("cannot guard interactive instance: "+std::to_string(result));
   instance.reset(handle);
   if(result==ERROR_ALREADY_EXISTS){runtime_log("duplicate panel launch skipped");return 0;}
  }
  mrzh::Config config(config_path);std::filesystem::path model=config.get("model","path","models/mrzh-fix.onnx");if(model.is_relative())model=std::filesystem::absolute(model);
  const std::string input_executable=config.get("input","executable","lifeafter.exe");
  const auto game_exe=std::filesystem::path(wide(input_executable)).filename().wstring();
  const auto game_class=wide(config.get("input","window_class",""));
  auto next_order_check=std::chrono::steady_clock::time_point::min();
  std::string last_order_event;
  const auto mode=config.get("model","detector","onnx");
  if(mode!="pair" && mode!="onnx")throw std::runtime_error("unknown detector: "+mode);
  const bool paired=mode=="pair";
  const int width=paired?config.get_int("pair","size",mrzh::pair_capture_size):config.get_int("capture","width",320);
  const int height=paired?width:config.get_int("capture","height",320);
  mrzh::DxgiCapture capture(config.get_int("capture","output_index",0),width,height);
  if(test_latest_capture){
   mrzh::LatestCapture latest(capture,config.get_int("capture","timeout_ms",100));
   mrzh::Frame sample;std::uint64_t cursor=0,skipped=0;const int count=std::max(1,frame_limit>0?frame_limit:120);
   std::vector<double> ages;ages.reserve(count);std::uint64_t pointer_only=0;
   for(int i=0;i<count;++i){std::string error;const auto event=latest.next(sample,cursor,error);
    if(event!=mrzh::CaptureSignal::frame)throw std::runtime_error("latest capture check: "+error);
    if(sample.width!=capture.capture_width()||sample.height!=capture.capture_height()||sample.bgra.size()!=static_cast<size_t>(sample.width)*sample.height*4)throw std::runtime_error("latest capture returned an invalid frame");
    skipped+=sample.capture_skipped;pointer_only+=sample.pointer_only_skipped;
    if(sample.present_age_ms>=0)ages.push_back(sample.present_age_ms);
    if(i+1<count)Sleep(30); // force the consumer behind capture to exercise latest-only replacement
   }
   std::sort(ages.begin(),ages.end());
   const auto percentile=[&](double q){const double p=(ages.size()-1)*q;const auto lo=static_cast<size_t>(p),hi=static_cast<size_t>(std::ceil(p));return ages[lo]+(ages[hi]-ages[lo])*(p-lo);};
   double age_sum=0;for(const double age:ages)age_sum+=age;
   std::cout<<"latest_capture_frames="<<count<<" skipped="<<skipped<<" pointer_only="<<pointer_only<<" final_sequence="<<cursor<<" size="<<sample.width<<'x'<<sample.height
            <<" present_age_n="<<ages.size()<<" mean_ms="<<(ages.empty()?0:age_sum/ages.size())
            <<" p95_ms="<<(ages.empty()?0:percentile(.95))<<'\n';return 0;
  }
  const int requested_focus=config.get_int("pair","focus",0);
  const int requested_height=config.get_int("pair","focus_height",0);
  const auto focus_size=[&]() -> mrzh::PairFocus {
    if(!paired)return {};
    const int size=std::min(capture.capture_width(),capture.capture_height());
    const int side=requested_focus>0?std::min(size,requested_focus):
      std::max(1,size-2*mrzh::pair_margin.pixels(mrzh::pair_margin.x,capture.desktop_height()));
    return {side,requested_height>0?std::min(capture.capture_height(),requested_height):side};
  };
  auto pair_focus=focus_size();
  if(test_latest_pipeline){
   mrzh::LatestCapture latest(capture,config.get_int("capture","timeout_ms",100));
   std::unique_ptr<mrzh::PairDetector> pair_test;std::unique_ptr<mrzh::OrtDetector> person_test;
   const float first=config.get_float(paired?"pair":"model",paired?"red":"confidence",0.79F);
   const float second=config.get_float(paired?"pair":"model",paired?"blue":"iou",0.64F);
   if(paired)pair_test=std::make_unique<mrzh::PairDetector>();
   else person_test=std::make_unique<mrzh::OrtDetector>(model.wstring(),config.get_int("model","input_size",320),first,second,config.get_bool("model","use_cuda",true)&&!force_cpu);
   mrzh::Frame sample;std::uint64_t cursor=0,skipped=0;const int count=std::max(1,frame_limit>0?frame_limit:120);
   std::vector<double> ages,inference,consumer_wait;ages.reserve(count);inference.reserve(count);
   consumer_wait.reserve(count);std::uint64_t pointer_only=0;
   for(int i=0;i<count;++i){std::string error;const auto event=latest.next(sample,cursor,error);
    if(event!=mrzh::CaptureSignal::frame)throw std::runtime_error("latest pipeline check: "+error);
    const auto ready=std::chrono::steady_clock::now();double infer_ms=0;
    if(pair_test)pair_test->infer(sample,capture.desktop_height(),first,second,infer_ms,pair_focus);
    else person_test->infer(sample,infer_ms);
    const auto decision=std::chrono::steady_clock::now();
    if(sample.present_age_ms>=0)ages.push_back(sample.present_age_ms+std::chrono::duration<double,std::milli>(decision-ready).count());
    inference.push_back(infer_ms);consumer_wait.push_back(sample.consumer_wait_ms);
    skipped+=sample.capture_skipped;pointer_only+=sample.pointer_only_skipped;
   }
   std::sort(ages.begin(),ages.end());std::sort(inference.begin(),inference.end());
   std::sort(consumer_wait.begin(),consumer_wait.end());
   const auto p95=[](const std::vector<double>& values){if(values.empty())return 0.0;const double p=(values.size()-1)*.95;const auto lo=static_cast<size_t>(p),hi=static_cast<size_t>(std::ceil(p));return values[lo]+(values[hi]-values[lo])*(p-lo);};
   double age_sum=0,infer_sum=0,wait_sum=0;
   for(const double value:ages)age_sum+=value;
   for(const double value:inference)infer_sum+=value;
   for(const double value:consumer_wait)wait_sum+=value;
   std::cout<<"latest_pipeline_frames="<<count<<" skipped="<<skipped<<" pointer_only="<<pointer_only<<" capture_sequence="<<cursor
            <<" present_to_decision_mean_ms="<<(ages.empty()?0:age_sum/ages.size())<<" p95_ms="<<p95(ages)
            <<" infer_mean_ms="<<(inference.empty()?0:infer_sum/inference.size())<<" infer_p95_ms="<<p95(inference)
            <<" consumer_wait_mean_ms="<<(consumer_wait.empty()?0:wait_sum/consumer_wait.size())
            <<" consumer_wait_p95_ms="<<p95(consumer_wait)<<'\n';return 0;
  }
  if(paired)runtime_log("pair capture="+std::to_string(capture.capture_width())+"x"+std::to_string(capture.capture_height())+
                       " focus="+std::to_string(pair_focus.width)+"x"+std::to_string(pair_focus.height));
  if(test_capture_recovery){std::string recovery_error;if(!capture.recover(recovery_error))throw std::runtime_error("capture recovery self-test failed: "+recovery_error);}
  mrzh::PanelSettings active=load_panel(config);
  std::unique_ptr<mrzh::OrtDetector> person;
  std::unique_ptr<mrzh::PairDetector> pair;
  if(paired){
   pair=std::make_unique<mrzh::PairDetector>();
   active.confidence=config.get_float("pair","red",0.79F);
   active.iou=config.get_float("pair","blue",0.64F);
  }else{
   person=std::make_unique<mrzh::OrtDetector>(model.wstring(),config.get_int("model","input_size",320),
      active.confidence,active.iou,config.get_bool("model","use_cuda",true)&&!force_cpu);
  }
  const std::string provider=paired?"skull_pair":person->provider();
  const std::string detector_name=paired?"ring_chest82+curve394+arc24+down24+top120":model.string();
  mrzh::AimmyPointerMotion controller(movement_path(active.movement_path),active.aimmy_sensitivity,active.ema_enabled,active.ema_smoothing,active.exponential_edge_boost,active.exponential_min_speed);std::mt19937 jitter_rng(std::random_device{}());
  mrzh::KalmanTracker tracker(active.process_noise,active.measurement_noise);mrzh::TargetLock target_lock;
  mrzh::SyncTrack sync;
  mrzh::MotionHints hints;
  std::vector<mrzh::Detection> detections;
  mrzh::Calibration calibration(config);
  const auto& camera=calibration.camera;
  HWND active_game{};
  const int configured_hotkey=config.get_int("hotkey","key",VK_F8);mrzh::Hotkey hotkey(configured_hotkey==VK_F12?VK_F8:configured_hotkey);
  mrzh::Trace trace(headless?"runs/trace/headless":"runs/trace");
  runtime_log(trace.directory().empty()?"trace unavailable":"trace="+trace.directory().string());
  mrzh::MouseOutput mouse_output(game_exe,game_class,[&trace](const mrzh::MouseOutputEvent& e){trace.record(e);});
  mrzh::PanelSettings saved=active;int saved_hotkey=hotkey.key();
  const auto persist=[&]{
   auto settings=active;
   if(paired){
    config.set("pair","red",std::to_string(active.confidence));
    config.set("pair","blue",std::to_string(active.iou));
    const auto original=load_panel(config);
    settings.confidence=original.confidence;
    settings.iou=original.iou;
    settings.preferred_class=original.preferred_class;
   }
   save_panel(config,settings,hotkey.key(),config_path);
   saved=active;saved_hotkey=hotkey.key();
  };
  std::unique_ptr<mrzh::PreviewWindow> preview;std::unique_ptr<mrzh::OverlayWindow> overlay;
  if(!headless&&config.get_bool("display","preview",true)){
   constexpr int panel_reserve=400,edge_margin=8;const int left_space=capture.capture_left()-capture.desktop_left(),right_space=capture.desktop_right()-capture.capture_right();const bool place_left=left_space>=right_space;const int side_space=place_left?left_space:right_space;
   const int preview_width=std::max(1,std::min(width,side_space-panel_reserve));
   const int preview_height=std::max(1,static_cast<int>(std::lround(static_cast<double>(capture.capture_height())*preview_width/capture.capture_width())));
   const int window_x=place_left?capture.desktop_left()+edge_margin:capture.capture_right()+edge_margin;
    preview=std::make_unique<mrzh::PreviewWindow>(preview_width,preview_height,window_x,capture.desktop_top()+edge_margin,active,paired);
    if(paired){
      const bool space=preview->keyboard_available()&&config.get_bool("repeat","space",true);
      const bool side=preview->raw_available()&&config.get_bool("repeat","side",true);
      const int repeat_interval=config.get_int("repeat","interval_ms",100);
      const int repeat_hold=config.get_int("repeat","hold_ms",150);
      preview->repeat.configure(space,side,repeat_interval,repeat_hold);
      runtime_log("repeat space="+std::to_string(space)+" xbutton2="+std::to_string(side)+
                  " interval_ms="+std::to_string(preview->repeat.period())+
                  " hold_ms="+std::to_string(preview->repeat.hold_threshold())+
                  " toggle="+std::to_string(hotkey.key()));
    }
    overlay=std::make_unique<mrzh::OverlayWindow>(capture.capture_left(),capture.capture_top(),capture.capture_width(),capture.capture_height());
    if(!overlay->available()){preview->set_overlay_available(false,overlay->unavailable_reason());active.overlay_enabled=false;}else overlay->set_enabled(active.overlay_enabled);
    hotkey.start_sampling();
  }
  const auto profile=config.get("control","near_policy","balanced");
  const auto policy=profile=="tight"?mrzh::NearPolicy::tight:
                    profile=="hold"?mrzh::NearPolicy::hold:
                    profile=="near2"?mrzh::NearPolicy::near2:mrzh::NearPolicy::balanced;
  const auto label=policy==mrzh::NearPolicy::tight?"near3-tight":
                   policy==mrzh::NearPolicy::hold?"near4-hold":
                   policy==mrzh::NearPolicy::near2?"near2":"near3-balanced";
  runtime_log("camera raw="+std::to_string(preview&&preview->raw_available())+" "+calibration.settings()+" sync_policy="+label+" motion_keys=caps mid_far_gain=1.03");
  const auto calibration_error=[&](const std::exception& e){
    mouse_output.reset();runtime_log(e.what());calibration.stop(*pair,*preview,L"标定失败，请检查日志");
  };
  std::unique_ptr<mrzh::LatestCapture> latest_capture;
  if(preview)latest_capture=std::make_unique<mrzh::LatestCapture>(capture,config.get_int("capture","timeout_ms",100));
  if(preview)preview->set_hotkey_status(hotkey.enabled(),mrzh::Hotkey::name(hotkey.key()),false);
  mouse_output.configure(1.0F,active.max_speed);
  const std::string input_mode=preview?"key_state_no_hooks":"disabled_headless";
  bool recovered_pair=false;
  const auto reset_pair=[&]{
   if(pair)pair->reset_history();
   if(recovered_pair)detections.clear();
   recovered_pair=false;
  };
  const auto refresh_input=[&]{
   if(!preview)return;
   const auto events=hotkey.refresh(!calibration.running());
   if(events.presses && calibration.running()){
    const auto foreground=GetForegroundWindow();
    if(events.presses==1 && calibration.automatic() && !calibration.measuring() && foreground &&
       mrzh::matches_game(foreground,game_exe,game_class) && preview->output_armed()){
      calibration.confirm(*preview);runtime_log("program probe confirmed");
    }else calibration.stop(*pair,*preview,L"已取消标定，保留原值");
   }
   if(events.stop){
    if(preview->output_armed())runtime_log("emergency stop: output disarmed");
    preview->set_output_armed(false);
    if(calibration.running())calibration.stop(*pair,*preview,L"已停止标定");
   }
   if(events.stop||events.presses){
    reset_pair();
    mouse_output.reset();tracker.reset();target_lock.reset();sync.reset();controller.reset();
    preview->set_hotkey_status(hotkey.enabled(),mrzh::Hotkey::name(hotkey.key()),false);
    if(events.presses){
      std::string message="toggle presses="+std::to_string(events.presses)+" aim="+(hotkey.enabled()?"on":"off");
      if(events.activated){
        const auto start=std::chrono::steady_clock::now();
        const bool started=PlaySoundW(MAKEINTRESOURCEW(101),GetModuleHandleW(nullptr),
                                      SND_RESOURCE|SND_ASYNC|SND_NODEFAULT)!=FALSE;
        const double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        message+=std::string(" chime=")+(started?"started":"failed")+" submit_ms="+std::to_string(elapsed);
      }
      mouse_diagnostic_log(message);
    }
   }
  };
  std::cout<<"provider="<<provider<<" model="<<detector_name<<" output_enabled="<<(preview?"true":"false")<<" aim_enabled=false\n"<<"capture="<<capture.description()<<'\n'<<"overlay="<<(overlay?(overlay->available()?"available_capture_excluded":"unavailable"):"disabled_headless")<<" input="<<input_mode<<'\n';
  runtime_log("started; detector="+provider+"; model="+detector_name+"; input="+input_mode+"; movement_path="+movement_path_name(active.movement_path)+"; "+capture.description());
  auto previous=std::chrono::steady_clock::now(),diagnostic_previous=previous;int frames=0;bool frame_dumped=false;MouseDiagnostic mouse_diagnostic;mouse_diagnostic.reset(mouse_output);if(preview)mouse_diagnostic_log("session started; input="+input_mode+"; output=foreground_sendinput; target="+input_executable);
  auto panel_refresh_previous=previous-std::chrono::milliseconds(20);
  auto visual_refresh_previous=previous-std::chrono::milliseconds(33);
  unsigned repeat_space=0,repeat_side=0,repeat_failed=0,repeat_space_short=0,repeat_side_short=0,repeat_space_long=0,repeat_side_long=0;
  auto repeat_log_previous=previous;
  const auto log_repeat=[&]{
    const auto& keys=preview->repeat;
    if(keys.space_count()==repeat_space && keys.side_count()==repeat_side && keys.failures()==repeat_failed &&
       keys.space_short_count()==repeat_space_short && keys.side_short_count()==repeat_side_short &&
       keys.space_long_count()==repeat_space_long && keys.side_long_count()==repeat_side_long)return;
    repeat_space=keys.space_count();repeat_side=keys.side_count();repeat_failed=keys.failures();
    repeat_space_short=keys.space_short_count();repeat_side_short=keys.side_short_count();
    repeat_space_long=keys.space_long_count();repeat_side_long=keys.side_long_count();
    mouse_diagnostic_log("repeat total space="+std::to_string(repeat_space)+" xbutton2="+
                         std::to_string(repeat_side)+" short="+std::to_string(repeat_space_short)+
                         ","+std::to_string(repeat_side_short)+" long="+std::to_string(repeat_space_long)+
                         ","+std::to_string(repeat_side_long)+" failed="+std::to_string(repeat_failed));
  };
  mrzh::Frame frame,incoming; // retain the previous crop by swapping buffers
  std::uint64_t capture_cursor=0;
  unsigned timeouts=0;
  double pump_ms=0,settings_ms=0,prior_calibration_ms=0,prior_visual_ms=0;
  const auto elapsed_ms=[](auto start,auto end){return std::chrono::duration<double,std::milli>(end-start).count();};
  while(frame_limit<=0||frames<frame_limit){
   const auto pump_start=std::chrono::steady_clock::now();
   if(preview&&!preview->pump()){runtime_log("normal exit requested: "+utf8(preview->close_reason()));break;}
   if(preview&&preview->consume_bind_request()){
    if(calibration.running())calibration.stop(*pair,*preview,L"重新绑定，标定取消");
    hotkey.begin_capture();
    reset_pair();
    tracker.reset();target_lock.reset();sync.reset();controller.reset();mouse_output.reset();
   }
   refresh_input();
   if(preview&&hotkey.capturing())hotkey.poll_capture();
   const int previous_path=active.movement_path;
   const auto loop_start=std::chrono::steady_clock::now();
   pump_ms+=elapsed_ms(pump_start,loop_start);
   if(preview&&loop_start-panel_refresh_previous>=std::chrono::milliseconds(20)){
    panel_refresh_previous=loop_start;
    preview->set_hotkey_status(hotkey.enabled(),mrzh::Hotkey::name(hotkey.key()),hotkey.capturing());
    active=preview->settings();
    if(person)person->set_thresholds(active.confidence,active.iou);
    controller.configure(movement_path(active.movement_path),active.aimmy_sensitivity,active.ema_enabled,active.ema_smoothing,active.exponential_edge_boost,active.exponential_min_speed);
    tracker.configure(active.process_noise,active.measurement_noise);
    mouse_output.configure(1.0F,active.max_speed);
    if(overlay)overlay->set_enabled(active.overlay_enabled);
    if(preview->consume_reset_request()){reset_pair();tracker.reset();target_lock.reset();sync.reset();controller.reset();mouse_output.reset();}
    if(preview->consume_save_request())persist();
   }
   if(active.movement_path!=previous_path){
    reset_pair();
    mouse_output.reset();target_lock.reset();sync.reset();tracker.reset();
    mouse_diagnostic_log("movement_path="+movement_path_name(active.movement_path));
   }
   if(preview && pair){
    if(auto request=preview->consume_calibration()){
     try{
      if(!calibration.running() && (hotkey.enabled()||hotkey.capturing())){
        preview->calibration_status(L"请先关闭辅瞄并结束按键绑定",false);
      }else {reset_pair();calibration.button(*pair,*preview,trace.directory().string(),*request);}
      if(calibration.running())runtime_log(*request?"program probe awaiting confirmation":"calibration started hand");
     }catch(const std::exception& e){calibration_error(e);}
    }
    preview->update_repeat(active_game,hotkey.key(),hotkey.capturing()||calibration.running());
    if(loop_start-repeat_log_previous>=std::chrono::seconds(1)){
      log_repeat();
      repeat_log_previous=loop_start;
    }
   }
   if(overlay&&active.overlay_enabled&&std::chrono::steady_clock::now()>=next_order_check){
    next_order_check=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);
    const auto event=overlay->maintain_order(GetForegroundWindow(),game_exe,game_class);
    if(!event.empty()&&event!=last_order_event)runtime_log(event);
    last_order_event=event;
   }
   mrzh::FrameTrace row{};
   row.grab_start=std::chrono::steady_clock::now();
   settings_ms+=elapsed_ms(loop_start,row.grab_start);
   std::string error;mrzh::CaptureResult capture_result=mrzh::CaptureResult::frame;
   if(latest_capture){
    const auto event=latest_capture->next(incoming,capture_cursor,error,true);
    if(event==mrzh::CaptureSignal::idle)continue;
    if(event==mrzh::CaptureSignal::frame)std::swap(frame,incoming);
    if(event==mrzh::CaptureSignal::recoverable_error){capture_result=mrzh::CaptureResult::recoverable_error;}
    else if(event==mrzh::CaptureSignal::recovered){
     if(overlay)overlay->reposition(capture.capture_left(),capture.capture_top(),capture.capture_width(),capture.capture_height());
     runtime_log("DXGI capture recovered; aim state preserved; "+capture.description());continue;
    }else if(event==mrzh::CaptureSignal::fatal_error){capture_result=mrzh::CaptureResult::fatal_error;}
   }else{
    capture_result=capture.grab(incoming,config.get_int("capture","timeout_ms",100),error);
    if(capture_result==mrzh::CaptureResult::frame)std::swap(frame,incoming);
   }
   row.ready=std::chrono::steady_clock::now();
   if(frame.presented_at!=std::chrono::steady_clock::time_point{})
     frame.present_age_ms=std::chrono::duration<double,std::milli>(row.ready-frame.presented_at).count();
   if(capture_result==mrzh::CaptureResult::timeout){
    ++timeouts;
    if(headless && frame_limit>0 && timeouts==10)
     runtime_log("headless DXGI waiting for new frame; consecutive_timeouts=10 completed="+
                 std::to_string(frames)+"/"+std::to_string(frame_limit));
    continue;
   }
   if(capture_result==mrzh::CaptureResult::recoverable_error){reset_pair();if(calibration.running())calibration.stop(*pair,*preview,L"采集异常，标定已停止");frame.bgra.clear();mouse_output.reset();tracker.reset();target_lock.reset();sync.reset();controller.reset();if(preview)preview->set_output_status(L"画面采集中断，鼠标输出已暂停，正在自动恢复",true);runtime_log(error);if(!latest_capture){Sleep(250);std::string recovery_error;if(capture.recover(recovery_error)){if(overlay)overlay->reposition(capture.capture_left(),capture.capture_top(),capture.capture_width(),capture.capture_height());runtime_log("DXGI capture recovered; aim state preserved; "+capture.description());}else runtime_log("DXGI recovery retry failed: "+recovery_error);}continue;}
   if(capture_result==mrzh::CaptureResult::fatal_error)throw std::runtime_error(error);
   if(!dump_frame_path.empty()&&!frame_dumped){save_bmp(frame,dump_frame_path);frame_dumped=true;std::cout<<"captured_frame="<<std::filesystem::absolute(dump_frame_path).string()<<'\n';}
   const auto now=std::chrono::steady_clock::now();const float dt=std::chrono::duration<float>(now-previous).count();previous=now;double inference_ms=0;
   pair_focus=focus_size();
   const auto path=movement_path(active.movement_path);
   const bool dual=paired&&path==mrzh::AimmyPath::sync;
   row.desktop_sequence=frame.desktop_sequence;
   const bool desktop_update=incoming.bgra.empty() || frame.desktop_sequence!=incoming.desktop_sequence;
   // An unrelated window can present while all pixels in the game crop stay fixed.
   row.crop_repeat=dual && desktop_update && frame.same_crop(incoming);
   row.sync.fresh=!dual || (desktop_update && !row.crop_repeat);
   if(row.sync.fresh){
    detections=paired?pair->infer(frame,capture.desktop_height(),active.confidence,active.iou,inference_ms,pair_focus,&row.stats)
                     :person->infer(frame,inference_ms);
    recovered_pair=row.stats.arc_side!=0;
   }
   // Apply taps and emergency stops observed during inference before output.
   refresh_input();
   const bool output_armed=preview&&preview->output_armed();
   if(calibration.automatic()&&!output_armed){
    mouse_output.reset();calibration.stop(*pair,*preview,L"已关闭输入，程序标定停止");
   }
   auto response=camera.automatic;
   if(preview && paired){
    HWND fg=GetForegroundWindow();
    if(fg!=active_game){
      HWND next=mrzh::matches_game(fg,game_exe,game_class)?fg:nullptr;
      if(next!=active_game){
        if(active_game && calibration.running())calibration.stop(*pair,*preview,L"已离开游戏，标定取消");
        reset_pair();hints={};active_game=next;sync.reset();target_lock.reset();tracker.reset();controller.reset();mouse_output.reset();
      }
    }
    preview->read_mouse((dual||calibration.running())?active_game:nullptr);
    if(active_game && (dual||calibration.running())){
      if(!hotkey.capturing()){
        using K=mrzh::MotionKeys;
        const unsigned held=hotkey.down(VK_CAPITAL)?K::dash:0u;
        row.sync.keys=hints.sample(held,row.ready);
      }else hints={};
      row.sync.hand=preview->hand.sample(row.ready,camera.hand);
      if(dual && !calibration.running())response=camera.for_frame(frame.present_age_ms,sync.timing_weight());
      row.sync.automatic=mouse_output.sample(row.ready,response);
    }
   }
   row.auto_delay_ms=response.delay_ms;
   const auto observed=sync.observation(row.ready,response.delay_ms-camera.automatic.delay_ms);
   const auto input_read=std::chrono::steady_clock::now();
   const mrzh::SentMotion::XY center{frame.width*.5f,frame.height*.5f};
   row.sync.policy=policy;
   row.sync.tracking_active=hotkey.enabled() && active_game && output_armed && !calibration.running();
   auto target=dual?sync.update(detections,center,active.preferred_class,active.single_target_lock,
         active.lock_radius,observed,camera.automatic.delay_ms,row.sync):
         target_lock.select(detections,center[0],center[1],active.preferred_class,active.single_target_lock,active.lock_radius);
   if(dual && row.sync.state==mrzh::SyncFrame::acquired){controller.reset();tracker.reset();}
   std::optional<std::array<float,2>> predicted;float control_x=0,control_y=0;
   std::optional<mrzh::SentMotion::Budget> budget;
   if(hotkey.enabled()&&target&&(!dual || (active_game&&output_armed))){
    predicted=tracker.update(target->center_x(),target->center_y(),dt);
    const float error_x=dual?row.sync.command[0]:target->center_x()-center[0];
    const float error_y=dual?row.sync.command[1]:target->center_y()-center[1];
    if(mrzh::uses_budget(path))budget=mrzh::SentMotion::Budget{row.ready,{error_x,error_y},mrzh::uses_close_range(path)};
    if(dual){
      budget=row.sync.budget(row.ready,camera.automatic,response);
      predicted=mrzh::SentMotion::XY{center[0]+error_x,center[1]+error_y};
      row.unseen=row.sync.pending();
    }else if(mrzh::uses_feedback(path))row.unseen=mouse_output.unseen(row.ready);
    const int jitter=std::clamp(active.mouse_jitter,0,15);
    std::uniform_int_distribution<int> random_jitter(-jitter,jitter);
    const float observation_dt=row.sync.state==mrzh::SyncFrame::continued?row.sync.age_ms*.001f:dt;
    const auto movement=dual?row.sync.drive(controller,camera.automatic,observation_dt,active.y_rate_multiplier):controller.output(error_x,error_y,dt,random_jitter(jitter_rng),random_jitter(jitter_rng),row.unseen,active.y_rate_multiplier);
    control_x=movement[0];
    control_y=movement[1];
   }else if(row.sync.fresh&&(!target||dual)){tracker.reset();controller.reset();}
   mrzh::MouseMoveResult move_result=mrzh::MouseMoveResult::idle;
   row.decision=std::chrono::steady_clock::now();
   row.frame=static_cast<std::uint64_t>(frames)+1;
   row.aim=hotkey.enabled();row.armed=output_armed;
   row.probe=calibration.measuring()&&output_armed&&active_game;
   if(row.probe){
    if(desktop_update){
      const auto snapshot=mouse_output.snapshot();
      const bool busy=snapshot.pending || snapshot.sent_x!=row.sync.automatic.counts[0] || snapshot.sent_y!=row.sync.automatic.counts[1];
      const auto step=calibration.step(row.ready,row.sync,busy);
      control_x=float(step[0]);control_y=float(step[1]);
      if(step[0]||step[1])move_result=mouse_output.move(control_x,control_y,row.frame,&row.sequence);
    }
   }else if(output_armed&&row.aim&&target&&(!dual||active_game))
    move_result=mouse_output.move(control_x,control_y,row.frame,&row.sequence,budget);
   else if(row.sync.fresh||!output_armed||!row.aim||!active_game)
    mouse_output.reset(output_armed&&row.aim&&mrzh::uses_budget(path));
   row.dt_ms=dt*1000.;row.inference_ms=inference_ms;row.timeouts=latest_capture?frame.capture_timeouts:timeouts;timeouts=0;
   row.accumulated=frame.accumulated;row.capture_skipped=frame.capture_skipped;row.present_age_ms=frame.present_age_ms;
   row.pointer_only_skipped=frame.pointer_only_skipped;
   row.consumer_wait_ms=frame.consumer_wait_ms;
   row.acquire_ms=frame.acquire_ms;row.copy_submit_ms=frame.copy_submit_ms;
   row.map_wait_ms=frame.map_wait_ms;row.row_copy_ms=frame.row_copy_ms;
   row.left=capture.capture_left();row.top=capture.capture_top();
   row.width=frame.width;row.height=frame.height;row.focus=pair_focus.width;row.focus_height=pair_focus.height;
   row.detections=static_cast<int>(detections.size());row.target=target;
   row.control_x=control_x;row.control_y=control_y;row.settings=active;
   row.pump_ms=pump_ms;row.settings_ms=settings_ms;
   row.prior_calibration_ms=prior_calibration_ms;row.prior_visual_ms=prior_visual_ms;
   pump_ms=settings_ms=prior_calibration_ms=prior_visual_ms=0;
   trace.record(row);
   if(calibration.running() && active_game && desktop_update){
    const auto calibration_start=std::chrono::steady_clock::now();
    try{
      if(calibration.process(*pair,*preview,frame,row.ready,input_read,row.sync,persist)){
        reset_pair();
        mouse_output.reset();sync.reset();controller.reset();tracker.reset();
        runtime_log("calibration ended "+calibration.settings()+" samples="+std::to_string(calibration.sample_count()));
      }
    }catch(const std::exception& e){calibration_error(e);}
    prior_calibration_ms=elapsed_ms(calibration_start,std::chrono::steady_clock::now());
   }
   const auto visual_start=std::chrono::steady_clock::now();
   if(preview&&row.sync.fresh){mouse_diagnostic.record(hotkey.enabled(),output_armed,detections,target,control_x,control_y,move_result,mouse_output);if(now-diagnostic_previous>=std::chrono::seconds(1)){mouse_diagnostic_log(mouse_diagnostic.summary());mouse_diagnostic.reset(mouse_output);diagnostic_previous=now;}}
   if(preview&&row.sync.fresh&&now-visual_refresh_previous>=std::chrono::milliseconds(33)){
    visual_refresh_previous=now;
    const auto output_state=mouse_output.snapshot();
    if(row.probe)preview->set_output_status(L"正在程序标定，再按开关键停止",false);else if(!output_armed)preview->set_output_status(L"真实输入：关（F12 紧急停止）",true);else if(!hotkey.enabled())preview->set_output_status(L"真实输入：已就绪，等待开启辅瞄",false);else if(!target)preview->set_output_status(L"真实输入：已就绪，等待识别目标",false);else if(output_state.last_error==ERROR_NOT_FOUND&&!output_state.pending)preview->set_output_status(L"真实输入：未找到 "+wide(input_executable)+L" 游戏窗口",true);else if(output_state.last_error==ERROR_NOT_READY&&!output_state.pending)preview->set_output_status(L"真实输入：请先切回游戏前台",true);else if(output_state.failed_count>0&&output_state.last_send_count==0&&!output_state.pending)preview->set_output_status(L"真实输入：发送失败，请尝试管理员运行",true);else preview->set_output_status(L"真实输入：工作中（F12 紧急停止）",false);
   }
   ++frames;const int print_every=config.get_int("display","print_every",30);if(frames==1||frames%print_every==0)std::cout<<"frame="<<frames<<" aim="<<(hotkey.enabled()?"on":"off")<<" detections="<<detections.size()<<" inference_ms="<<inference_ms<<" control="<<control_x<<','<<control_y<<" aimmy_sensitivity="<<active.aimmy_sensitivity<<" ema="<<(active.ema_enabled?"on":"off")<<'\n';
   if(row.sync.fresh&&now-visual_refresh_previous<std::chrono::milliseconds(1)){
    if(preview)preview->update(frame,detections,target,predicted,control_x,control_y,inference_ms,provider);
    if(overlay){const auto sent=mouse_output.last_delta();overlay->update(detections,target,predicted,hotkey.enabled(),control_x,control_y,active.aimmy_sensitivity,active.ema_smoothing,active.ema_enabled,sent[0],sent[1],inference_ms);}
   }
   prior_visual_ms=elapsed_ms(visual_start,std::chrono::steady_clock::now());
  }
  latest_capture.reset();
  if(preview){log_repeat();if(mouse_diagnostic.frames>0)mouse_diagnostic_log(mouse_diagnostic.summary());mouse_diagnostic_log("session stopped");active=preview->settings();if(!same_panel(active,saved)||hotkey.key()!=saved_hotkey)persist();}
  runtime_log("stopped normally after "+std::to_string(frames)+" frames");std::cout<<"completed_frames="<<frames<<'\n';return 0;
 }catch(const std::exception& e){runtime_log(std::string("fatal: ")+e.what());std::cerr<<"fatal: "<<e.what()<<'\n';if(!headless)MessageBoxW(nullptr,wide(std::string("程序遇到错误，详情已写入 runs\\mrzh.log：\n")+e.what()).c_str(),L"MRZH 运行错误",MB_OK|MB_ICONERROR);return 1;}
}
