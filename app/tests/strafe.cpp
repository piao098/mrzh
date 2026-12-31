// Explicitly started, foreground-only measurement. No mouse or keyboard output.
#include "config.hpp"
#include "dxgi_capture.hpp"
#include "overlay.hpp"
#include <mmsystem.h>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <fcntl.h>
#include <io.h>
#include <iomanip>
#include <iostream>
#include <string_view>

using Clock=std::chrono::steady_clock;
constexpr int width=960,height=480;

int main(int argc,char** argv) try {
  if(argc!=3 || std::string_view(argv[1])!="--observe" || _isatty(_fileno(stdout)))return 2;
  _setmode(_fileno(stdout),_O_BINARY);
  SetProcessDPIAware(); // Match DXGI physical pixels on scaled displays.
  const mrzh::Config cfg("configs/default.ini");
  auto wide=[](const std::string& s){
    return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(s.data()),s.size())).wstring();
  };
  const auto exe=std::filesystem::path(wide(cfg.get("input","executable","lifeafter.exe"))).filename().wstring();
  const auto cls=wide(cfg.get("input","window_class"));
  const auto deadline=Clock::now()+std::chrono::seconds(90);
  HWND game{};
  while(Clock::now()<deadline){
    game=GetForegroundWindow();
    if(mrzh::matches_game(game,exe,cls))break;
    Sleep(50);
  }
  if(!mrzh::matches_game(game,exe,cls))return 3;
  mrzh::DxgiCapture capture(cfg.get_int("capture","output_index",0),width,height);
  if(capture.capture_width()!=width || capture.capture_height()!=height)return 4;
  auto foreground=[&](){
    RECT r{};
    POINT origin{};
    return GetForegroundWindow()==game && GetClientRect(game,&r) && ClientToScreen(game,&origin) &&
      origin.x<=capture.capture_left() && origin.x+r.right>=capture.capture_right() &&
      origin.y<=capture.capture_top() && origin.y+r.bottom>=capture.capture_top()+height;
  };
  if(!foreground())return 4;
  std::ofstream keys(argv[2]);
  if(!keys)return 5;
  keys<<"ms,a,d,poll_ms\n"<<std::fixed<<std::setprecision(4);
  const auto start=Clock::now();
  const auto ms=[&]{return std::chrono::duration<double,std::milli>(Clock::now()-start).count();};
  std::atomic<bool> done=false;
  std::jthread poll([&](std::stop_token stop){
    const bool timer=timeBeginPeriod(1)==TIMERR_NOERROR;
    double prev=ms(),first=-1;
    while(!stop.stop_requested() && GetForegroundWindow()==game){
      if(GetAsyncKeyState(VK_F12)&0x8000)break;
      const int a=(GetAsyncKeyState('A')&0x8000)!=0,d=(GetAsyncKeyState('D')&0x8000)!=0;
      const double t=ms();
      if(GetForegroundWindow()!=game)break;
      keys<<t<<','<<a<<','<<d<<','<<t-prev<<'\n';
      prev=t;
      if(first<0 && (a||d))first=t;
      if(!keys || (first<0?t>=30000:t-first>=60000))break;
      Sleep(1);
    }
    if(timer)timeEndPeriod(1);
    done=true;
  });
  mrzh::Frame frame;
  std::vector<unsigned char> gray(width*height);
  double previous=-1;
  while(!done && foreground()){
    std::string error;
    const auto result=capture.grab(frame,25,error);
    const double ready=ms();
    if(result==mrzh::CaptureResult::timeout)continue;
    if(result!=mrzh::CaptureResult::frame){std::cerr<<error<<'\n';return 6;}
    const double present=ready-frame.present_age_ms;
    if(frame.present_age_ms<0 || present<=previous || present<0)continue;
    previous=present;
    for(size_t i=0;i<gray.size();++i){
      const auto* c=&frame.bgra[4*i];
      gray[i]=static_cast<unsigned char>((29*c[0]+150*c[1]+77*c[2])>>8);
    }
    if(done || !foreground())break;
    const double header[]={present,ready,double(frame.accumulated)};
    if(std::fwrite(header,sizeof(header),1,stdout)!=1 ||
       std::fwrite(gray.data(),gray.size(),1,stdout)!=1)return 7;
  }
  poll.request_stop();
  poll.join();
  keys.flush();
  return keys?0:5;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 8;}
