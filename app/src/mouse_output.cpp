#include "mouse_output.hpp"
#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <vector>
#include <windows.h>

namespace mrzh {
namespace {
std::wstring trim(std::wstring value){
  const auto first=std::find_if_not(value.begin(),value.end(),[](wchar_t c){return std::iswspace(c)!=0;});
  const auto last=std::find_if_not(value.rbegin(),value.rend(),[](wchar_t c){return std::iswspace(c)!=0;}).base();
  if(first>=last)return {};return std::wstring(first,last);
}
std::wstring filename(std::wstring value){value=trim(std::move(value));if(value.empty())return {};return std::filesystem::path(value).filename().wstring();}
bool equal_process(const std::wstring& a,const std::wstring& b){return !a.empty()&&!b.empty()&&_wcsicmp(filename(a).c_str(),filename(b).c_str())==0;}
}
void MouseOutput::configure(std::wstring allowed_process,float scale,float max_step){
  const std::wstring normalized=filename(std::move(allowed_process));
  if(_wcsicmp(normalized.c_str(),allowed_process_.c_str())!=0)motion_.reset();
  allowed_process_=normalized;scale_=std::clamp(scale,0.0F,2.0F);max_step_=std::clamp(max_step,1.0F,50.0F);
}
std::wstring MouseOutput::foreground_process_name(){
  const HWND window=GetForegroundWindow();if(!window)return {};
  DWORD process_id=0;GetWindowThreadProcessId(window,&process_id);if(process_id==0)return {};
  HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,process_id);if(!process)return {};
  std::vector<wchar_t> path(32768);DWORD size=static_cast<DWORD>(path.size());
  const bool ok=QueryFullProcessImageNameW(process,0,path.data(),&size)!=FALSE;CloseHandle(process);
  return ok?filename(std::wstring(path.data(),size)):std::wstring{};
}
MouseMoveResult MouseOutput::move(float x,float y){
  if(allowed_process_.empty()){motion_.reset();return MouseMoveResult::no_allowed_process;}
  if(!equal_process(allowed_process_,foreground_process_name())){motion_.reset();return MouseMoveResult::foreground_mismatch;}
  const auto delta=motion_.step(x,y,scale_,max_step_);if(delta[0]==0&&delta[1]==0)return MouseMoveResult::idle;
  INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=delta[0];input.mi.dy=delta[1];input.mi.dwFlags=MOUSEEVENTF_MOVE;
  return SendInput(1,&input,sizeof(input))==1?MouseMoveResult::sent:MouseMoveResult::send_failed;
}
void MouseOutput::reset(){motion_.reset();}
}
