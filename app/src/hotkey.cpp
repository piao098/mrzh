#include "hotkey.hpp"
#include <windows.h>
#include <array>
namespace mrzh {
bool Hotkey::down(int virtual_key){return (GetAsyncKeyState(virtual_key)&0x8000)!=0;}
bool Hotkey::poll_toggle(){
  if(capturing_)return false;
  const bool key_down=down(virtual_key_);
  if(suppress_until_release_){
    if(!key_down){suppress_until_release_=false;latch_.update(false);}
    return false;
  }
  return latch_.update(key_down);
}
void Hotkey::begin_capture(){capturing_=true;released_=false;}
std::optional<int> Hotkey::poll_capture(){
  if(!capturing_)return std::nullopt;
  bool any=false;for(int key=1;key<256;++key)if(down(key)){any=true;break;}
  if(!released_){if(!any)released_=true;return std::nullopt;}
  for(int key=1;key<256;++key){
    if(!down(key))continue;
    capturing_=false;
    if(key==VK_ESCAPE)return std::nullopt;
    virtual_key_=key;
    suppress_until_release_=true;
    return key;
  }
  return std::nullopt;
}
std::wstring Hotkey::name(int key){
  if(key==VK_LBUTTON)return L"Mouse Left";if(key==VK_RBUTTON)return L"Mouse Right";if(key==VK_MBUTTON)return L"Mouse Middle";if(key==VK_XBUTTON1)return L"Mouse Side 1";if(key==VK_XBUTTON2)return L"Mouse Side 2";
  const UINT scan=MapVirtualKeyW(static_cast<UINT>(key),MAPVK_VK_TO_VSC);LONG parameter=static_cast<LONG>(scan<<16);if(key==VK_LEFT||key==VK_UP||key==VK_RIGHT||key==VK_DOWN||key==VK_INSERT||key==VK_DELETE||key==VK_HOME||key==VK_END||key==VK_PRIOR||key==VK_NEXT||key==VK_DIVIDE||key==VK_NUMLOCK)parameter|=1<<24;
  std::array<wchar_t,64> buffer{};if(GetKeyNameTextW(parameter,buffer.data(),static_cast<int>(buffer.size()))>0)return buffer.data();return L"VK "+std::to_wstring(key);
}
}
