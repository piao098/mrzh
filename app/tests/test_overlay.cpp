#include "overlay.hpp"
#include <iostream>

namespace {
HWND test_overlay{};
BOOL CALLBACK find_overlay(HWND window,LPARAM){
  wchar_t name[64]{};
  if(GetClassNameW(window,name,64)&&wcscmp(name,L"MrzhOverlayWindow")==0)test_overlay=window;
  return TRUE;
}
bool above(HWND first, HWND second){
  for(HWND w=GetTopWindow(nullptr);w;w=GetWindow(w,GW_HWNDNEXT)){
    if(w==first)return true;
    if(w==second)return false;
  }
  return false;
}
}
#define CHECK(expr) do { if(!(expr)){std::cerr<<"overlay check failed: " #expr <<" at "<<__LINE__<<'\n';return 1;} } while(false)
int main(){
  // Only synthetic, offscreen windows owned by this test process. No input or activation.
  const HWND before=GetForegroundWindow();
  const int x=GetSystemMetrics(SM_XVIRTUALSCREEN)-600;
  mrzh::OverlayWindow layer(x,0,160,160);
  CHECK(layer.available());
  layer.set_enabled(true);
  EnumThreadWindows(GetCurrentThreadId(),find_overlay,0);
  CHECK(test_overlay&&IsWindowVisible(test_overlay));
  const HWND game=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"MRZH test",WS_POPUP,x,0,160,160,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
  CHECK(game);
  constexpr UINT flags=SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOSIZE|SWP_NOMOVE;
  const auto repair=[&]{return layer.maintain_order(game,L"mrzh_overlay_tests.exe",L"Static");};
  for(int i=0;i<3;++i){
    CHECK(SetWindowPos(game,HWND_TOPMOST,0,0,0,0,flags));
    CHECK(above(game,test_overlay));
    CHECK(GetWindowLongPtrW(test_overlay,GWL_EXSTYLE)&WS_EX_TOPMOST);
    CHECK(layer.maintain_order(game,L"unrelated.exe",L"").empty());
    CHECK(above(game,test_overlay));
    CHECK(repair()=="overlay order: game_above restored");
    CHECK(above(test_overlay,game));
    CHECK(repair().empty());
  }
  ShowWindow(test_overlay,SW_HIDE);
  CHECK(repair()=="overlay order: hidden restored");
  CHECK(SetWindowPos(test_overlay,HWND_NOTOPMOST,0,0,0,0,flags));
  CHECK(repair()=="overlay order: not_topmost restored");
  DWORD affinity{};
  CHECK(GetWindowDisplayAffinity(test_overlay,&affinity)&&affinity==WDA_EXCLUDEFROMCAPTURE);
  layer.set_enabled(false);
  CHECK(repair().empty()&&!IsWindowVisible(test_overlay));
  DestroyWindow(game);
  CHECK(GetForegroundWindow()==before);
  std::cout<<"overlay passed: 3 occlusions, hidden, demoted, disabled, unrelated, exclusion and focus preserved\n";
}
