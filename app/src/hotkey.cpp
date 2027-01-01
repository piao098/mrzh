#include "hotkey.hpp"
#include <windows.h>
#include <array>
#include <chrono>
namespace mrzh {
void Hotkey::start_sampling(){
  sample();
  worker_=std::jthread([this](std::stop_token stop){
    while(!stop.stop_requested()){
      std::this_thread::sleep_for(std::chrono::milliseconds(4));
      sample();
    }
  });
}

bool Hotkey::down(int virtual_key){return (GetAsyncKeyState(virtual_key)&0x8000)!=0;}
void Hotkey::sample_locked(){
  if(read_(VK_F12))pending_.stop=true;
  if(pending_.stop||capturing_){
    pending_.presses=0;
    was_down_=true;
    return;
  }
  const bool pressed=read_(virtual_key_);
  if(pressed&&!was_down_)++pending_.presses;
  was_down_=pressed;
}
void Hotkey::sample(){
  std::scoped_lock lock(mutex_);
  sample_locked();
}
Hotkey::Events Hotkey::refresh(bool toggle){
  std::scoped_lock lock(mutex_);
  sample_locked();
  auto events=pending_;
  pending_={};
  if(events.stop){enabled_=false;capturing_=false;}
  else if(toggle&&events.presses%2!=0){
    enabled_=!enabled_;
    events.activated=enabled_;
  }
  return events;
}
void Hotkey::begin_capture(){
  std::scoped_lock lock(mutex_);
  capturing_=true;released_=false;enabled_=false;
  pending_.presses=0;was_down_=true;
}
std::optional<int> Hotkey::poll_capture(){
  std::scoped_lock lock(mutex_);
  if(!capturing_)return std::nullopt;
  if(pending_.stop||read_(VK_F12)){
    pending_.stop=true;capturing_=false;return std::nullopt;
  }
  // Do not bind a button already held when the panel entered binding mode.
  for(int key=1;key<256;++key){
    if(!read_(key))continue;
    if(!released_)return std::nullopt;
    capturing_=false;
    if(key==VK_ESCAPE||key==VK_F12)return std::nullopt;
    virtual_key_=key;
    return key;
  }
  released_=true;
  return std::nullopt;
}
std::wstring Hotkey::name(int key){
  if(key==VK_LBUTTON)return L"鼠标左键";if(key==VK_RBUTTON)return L"鼠标右键";if(key==VK_MBUTTON)return L"鼠标中键";if(key==VK_XBUTTON1)return L"鼠标侧键 1";if(key==VK_XBUTTON2)return L"鼠标侧键 2";
  const UINT scan=MapVirtualKeyW(static_cast<UINT>(key),MAPVK_VK_TO_VSC);LONG parameter=static_cast<LONG>(scan<<16);if(key==VK_LEFT||key==VK_UP||key==VK_RIGHT||key==VK_DOWN||key==VK_INSERT||key==VK_DELETE||key==VK_HOME||key==VK_END||key==VK_PRIOR||key==VK_NEXT||key==VK_DIVIDE||key==VK_NUMLOCK)parameter|=1<<24;
  std::array<wchar_t,64> buffer{};if(GetKeyNameTextW(parameter,buffer.data(),static_cast<int>(buffer.size()))>0)return buffer.data();return L"按键编号 "+std::to_wstring(key);
}
}
