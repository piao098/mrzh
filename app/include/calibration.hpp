#pragma once
#include "config.hpp"
#include "pair_detector.hpp"
#include "preview.hpp"
#include <cmath>
#include <functional>

namespace mrzh {
class Calibration {
  using Time=SentMotion::Time;
  Config& config;
  Time start{};
  bool active{};
  void load(const std::string& key,SentMotion::Response& r){
    const auto get=[&](const char* suffix,float fallback,float low,float high){
      const float v=config.get_float("camera",key+suffix,fallback);
      return std::isfinite(v)?std::clamp(v,low,high):fallback;
    };
    r.scale={get("_x",.5f,.03f,5.f),get("_y",.65f,.03f,5.f)};
    r.delay_ms=get("_ms",50.f,12.f,96.f);r.spread_ms=get("_width",20.f,10.f,40.f);
  }
 public:
  Camera camera;
  explicit Calibration(Config& cfg):config(cfg){load("hand",camera.hand);load("auto",camera.automatic);}
  bool running() const{return active;}
  std::string settings() const{
    const auto describe=[](const SentMotion::Response& r){return std::to_string(r.scale[0])+","+std::to_string(r.scale[1])+","+std::to_string(r.delay_ms)+","+std::to_string(r.spread_ms);};
    return "hand="+describe(camera.hand)+" auto="+describe(camera.automatic);
  }
  void stop(PairDetector& pair,PreviewWindow& panel,const wchar_t* message){
    active=false;pair.calibration_cancel();panel.calibration_status(message,false);
  }
  void button(PairDetector& pair,PreviewWindow& panel,const std::string& folder){
    if(active){stop(pair,panel,L"已取消标定，保留原值");return;}
    if(folder.empty()){panel.calibration_status(L"无法创建标定记录",false);return;}
    pair.calibration_start(folder);start={};active=true;
    panel.calibration_status(L"请切回游戏，朝静物左右、上下\n来回移动鼠标，共 15 秒",true);
  }
  bool process(PairDetector& pair,PreviewWindow& panel,const Frame& frame,Time ready,Time read,
               const SyncFrame& row,const std::function<void()>& persist){
    if(start==Time{})start=ready;
    const auto ms=[](Time t){return std::chrono::duration<double,std::milli>(t.time_since_epoch()).count();};
    const double elapsed=ms(ready)-ms(start);
    pair.calibration_sample(frame,ms(ready),ms(read),row);
    if(elapsed<15000){
      const int left=15-int(elapsed/1000);
      if(left!=remaining){remaining=left;panel.calibration_status(L"朝静物左右、上下移动\n剩余 "+std::to_wstring(left)+L" 秒",true);}
      return false;
    }
    const auto fit=pair.calibration_finish();
    std::wstring changed;
    Config next=config;
    Camera candidate=camera;
    const auto apply=[&](int i,std::string key,const wchar_t* label,SentMotion::Response& r){
      if(!fit[i+2])return;
      changed+=label;
      for(int a=0;a<2;++a)if(fit[i+a]>0){
        r.scale[a]=fit[i+a];changed+=a?L"Y":L"X";
        next.set("camera",key+(a?"_y":"_x"),std::to_string(r.scale[a]));
      }
      r.delay_ms=fit[i+2];r.spread_ms=fit[i+3];
      next.set("camera",key+"_ms",std::to_string(r.delay_ms));
      next.set("camera",key+"_width",std::to_string(r.spread_ms));
    };
    apply(0,"hand",L" 手动",candidate.hand);apply(4,"auto",L" 程序",candidate.automatic);
    if(!changed.empty()){
      std::swap(next,config);
      try{persist();}catch(...){std::swap(next,config);throw;}
      camera=candidate;
    }
    panel.calibration_status(changed.empty()?L"有效移动不足，已保留原值":L"已保存："+changed+L"\n其余参数保留原值",false);
    active=false;return true;
  }
 private:
  int remaining{};
};
}
