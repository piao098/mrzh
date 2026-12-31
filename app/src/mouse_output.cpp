#include "mouse_output.hpp"
#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <utility>
#include <windows.h>

namespace mrzh {
namespace {
std::wstring lower(std::wstring value){std::transform(value.begin(),value.end(),value.begin(),[](wchar_t c){return static_cast<wchar_t>(std::towlower(c));});return value;}
struct FindContext {std::wstring executable_name;std::wstring window_class;HWND best{};long long best_area{-1};};
BOOL CALLBACK find_window(HWND window,LPARAM parameter){
  auto& context=*reinterpret_cast<FindContext*>(parameter);if(!IsWindowVisible(window))return TRUE;
  DWORD process_id{};GetWindowThreadProcessId(window,&process_id);if(!process_id)return TRUE;
  HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,process_id);if(!process)return TRUE;
  std::wstring path(32768,L'\0');DWORD size=static_cast<DWORD>(path.size());const BOOL queried=QueryFullProcessImageNameW(process,0,path.data(),&size);CloseHandle(process);if(!queried)return TRUE;path.resize(size);
  if(lower(std::filesystem::path(path).filename().wstring())!=context.executable_name)return TRUE;
  if(!context.window_class.empty()){wchar_t name[256]{};if(!GetClassNameW(window,name,256)||lower(name)!=context.window_class)return TRUE;}
  RECT client{};if(!GetClientRect(window,&client))return TRUE;const long long area=static_cast<long long>(client.right-client.left)*(client.bottom-client.top);if(area>context.best_area){context.best=window;context.best_area=area;}return TRUE;
}
MouseOutput::TargetResolver window_resolver(std::wstring executable_name,std::wstring window_class){
  executable_name=lower(std::filesystem::path(executable_name).filename().wstring());window_class=lower(std::move(window_class));
  return [executable_name=std::move(executable_name),window_class=std::move(window_class),cached=HWND{}]() mutable -> WindowTarget {
    auto describe=[](HWND window)->WindowTarget{RECT client{};if(!window||!IsWindow(window)||!GetClientRect(window,&client))return {};return {reinterpret_cast<std::uintptr_t>(window),std::max(0L,client.right-client.left),std::max(0L,client.bottom-client.top)};};
    if(auto target=describe(cached);target.handle&&target.width>0&&target.height>0)return target;
    FindContext context{executable_name,window_class};EnumWindows(find_window,reinterpret_cast<LPARAM>(&context));cached=context.best;return describe(cached);
  };
}
MouseOutput::ForegroundChecker foreground_checker(){return [](std::uintptr_t handle){const HWND foreground=GetForegroundWindow();return foreground&&GetAncestor(foreground,GA_ROOT)==reinterpret_cast<HWND>(handle);};}
MouseOutput::InputSender system_sender(){return [](int x,int y){INPUT input{};input.type=INPUT_MOUSE;input.mi.dwExtraInfo=mouse_signature;input.mi.dx=x;input.mi.dy=y;input.mi.dwFlags=MOUSEEVENTF_MOVE;SetLastError(ERROR_SUCCESS);return static_cast<unsigned int>(SendInput(1,&input,sizeof(input)));};}
}
MouseOutput::MouseOutput(std::wstring executable_name,std::wstring window_class,EventSink sink):MouseOutput(window_resolver(std::move(executable_name),std::move(window_class)),foreground_checker(),system_sender(),std::move(sink)){}
MouseOutput::MouseOutput(TargetResolver resolver,ForegroundChecker foreground_checker,InputSender input_sender,EventSink sink):sink_(std::move(sink)),resolve_target_(std::move(resolver)),is_foreground_(std::move(foreground_checker)),send_input_(std::move(input_sender)){worker_=std::jthread([this](std::stop_token stop){run(stop);});}
MouseOutput::~MouseOutput(){
  {std::scoped_lock lock(mutex_);worker_.request_stop();}
  work_ready_.notify_all();
}
void MouseOutput::discard_pending(MouseEventStatus reason){
  if(!pending_)return;
  ++dropped_count_;
  if(sink_)sink_({pending_->sequence,pending_->frame_id,pending_->delta,{},reason,0,0,0,
                  pending_->requested_at,std::chrono::steady_clock::now()});
  pending_.reset();
}
void MouseOutput::configure(float scale,float max_step){scale_=std::clamp(scale,0.0F,2.0F);max_step_=std::clamp(max_step,1.0F,600.0F);}
MouseMoveResult MouseOutput::move(float x,float y,std::uint64_t frame_id,std::uint64_t* sequence,
                                  std::optional<SentMotion::Budget> budget){
  if(sequence)*sequence=0;
  const auto delta=motion_.step(x,y,scale_,max_step_);
  const bool idle=delta[0]==0&&delta[1]==0;
  if(idle&&!budget)return MouseMoveResult::idle;
  {
    std::scoped_lock lock(mutex_);last_requested_=delta;
    discard_pending(MouseEventStatus::replaced);
    if(idle)return MouseMoveResult::idle;
    pending_=PendingMove{delta,++next_sequence_,frame_id,std::chrono::steady_clock::now(),budget};
    if(sequence)*sequence=pending_->sequence;
    ++queued_count_;
  }
  work_ready_.notify_one();return MouseMoveResult::queued;
}
void MouseOutput::reset(bool keep_sent_history){
  motion_.reset();std::unique_lock lock(mutex_);
  discard_pending(MouseEventStatus::reset_dropped);last_requested_={};
  send_finished_.wait(lock,[this]{return !in_flight_;});last_sent_={};
  if(!keep_sent_history)sent_motion_.reset();
}
SentMotion::Sample MouseOutput::sample(SentMotion::Time ready,SentMotion::Response response) const {
  std::scoped_lock lock(mutex_);
  auto s=sent_motion_.sample(ready,response);
  // Calibration needs session totals across hotkey resets, while tracking
  // intentionally starts a new local reference whenever the history resets.
  s.counts={sent_x_,sent_y_};s.last_send=last_success_;
  return s;
}
SentMotion::XY MouseOutput::unseen(SentMotion::Time ready) const {
  std::scoped_lock lock(mutex_);
  return sent_motion_.unseen(ready);
}
std::array<int,2> MouseOutput::last_delta() const{std::scoped_lock lock(mutex_);return last_sent_;}
MouseOutputSnapshot MouseOutput::snapshot() const{std::scoped_lock lock(mutex_);return {last_requested_,last_sent_,queued_count_,sent_count_,failed_count_,dropped_count_,sent_x_,sent_y_,last_send_count_,last_error_,target_window_,pending_.has_value()||in_flight_};}
void MouseOutput::run(std::stop_token stop){
  SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
  while(true){
    PendingMove move{};
    SentMotion::Counts delta{};
    {
      std::unique_lock lock(mutex_);work_ready_.wait(lock,[this,&stop]{return stop.stop_requested()||pending_.has_value();});
      if(stop.stop_requested()){discard_pending(MouseEventStatus::shutdown_dropped);break;}
      // Recheck after the previous send completes, even for an older decision.
      delta=pending_->budget ? sent_motion_.limit(*pending_->budget,pending_->delta) : pending_->delta;
      if(!delta[0]&&!delta[1]){
        discard_pending(MouseEventStatus::limited);
        last_sent_={};
        continue;
      }
      move=*pending_;pending_.reset();in_flight_=true;
    }
    const WindowTarget target=resolve_target_();unsigned int sent_count=0;std::uint32_t error=ERROR_SUCCESS;
    std::chrono::steady_clock::time_point send_at{};
    if(!target.handle||target.width<=0||target.height<=0)error=ERROR_NOT_FOUND;
    else if(!is_foreground_(target.handle))error=ERROR_NOT_READY;
    else {
      send_at=std::chrono::steady_clock::now();
      if((sent_count=send_input_(delta[0],delta[1]))!=1U){error=GetLastError();if(error==ERROR_SUCCESS)error=ERROR_GEN_FAILURE;}
    }
    const auto done=std::chrono::steady_clock::now();
    {
      std::scoped_lock lock(mutex_);target_window_=target.handle;last_send_count_=sent_count;last_error_=error;if(sent_count==1U){last_sent_=delta;++sent_count_;sent_x_+=delta[0];sent_y_+=delta[1];}else {last_sent_={};++failed_count_;}in_flight_=false;
      if(sent_count==1U){sent_motion_.record(send_at,delta);last_success_=send_at;}
      if(sink_)sink_({move.sequence,move.frame_id,move.delta,last_sent_,sent_count==1U?MouseEventStatus::sent:MouseEventStatus::rejected,error,sent_count,target.handle,move.requested_at,done,send_at});
    }
    send_finished_.notify_all();
  }
  {
    std::scoped_lock lock(mutex_);in_flight_=false;
  }
  send_finished_.notify_all();
}
}
