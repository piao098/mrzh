#pragma once
#include "config.hpp"
#include "probe.hpp"
#include "pair_detector.hpp"
#include "preview.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
#include <functional>

namespace mrzh {
class Calibration {
  using Time=SentMotion::Time;
  Config& config;
  Time start{};
  bool active{},program{},confirmed{};
  int samples{};
  Probe probe;
  std::vector<double> ages;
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
  explicit Calibration(Config& cfg):config(cfg){
    load("hand",camera.hand);load("auto",camera.automatic);
    // Older installations only have a ready-clock fit. Use the measured
    // reference for the previous 32/30 profile; leave unknown profiles alone.
    const auto& r=camera.automatic;
    const auto age=config.get_float("camera","auto_age_ms",r.delay_ms==32 && r.spread_ms==30?6.f:0.f);
    camera.reference_ms=std::isfinite(age)&&age>0&&age<=96?age:0.f;
    if(!config.get_bool("camera","age_compensation",true))camera.age_weight=0;
  }
  bool running() const{return active;}
  bool automatic() const{return active&&program;}
  bool measuring() const{return automatic()&&confirmed;}
  int sample_count() const{return samples;}
  void confirm(PreviewWindow& panel){
    confirmed=true;
    panel.calibration_status(L"程序标定中，请保持静止\n再按开关键或 F12 停止",true);
  }
  SentMotion::Counts step(Time now,const SyncFrame& row,bool pending){
    if(!measuring())return {};
    if(start==Time{}){start=now;probe.start(row.automatic.counts);}
    return probe.step(int(std::chrono::duration_cast<std::chrono::milliseconds>(now-start).count()),row.automatic.counts,pending);
  }
  std::string settings() const{
    const auto describe=[](const SentMotion::Response& r){return std::to_string(r.scale[0])+","+std::to_string(r.scale[1])+","+std::to_string(r.delay_ms)+","+std::to_string(r.spread_ms);};
    return "hand="+describe(camera.hand)+" auto="+describe(camera.automatic)+
           " sync_limit="+describe(SyncFrame::output_response(camera.automatic))+" sync_units=px1"+
           " auto_age_ms="+std::to_string(camera.reference_ms)+" age_weight="+std::to_string(camera.age_weight);
  }
  void stop(PairDetector& pair,PreviewWindow& panel,const wchar_t* message){
    active=false;pair.calibration_cancel();panel.calibration_status(message,false);
  }
  void button(PairDetector& pair,PreviewWindow& panel,const std::string& folder,bool automatic){
    if(active){stop(pair,panel,L"已取消标定，保留原值");return;}
    if(folder.empty()){panel.calibration_status(L"无法创建标定记录",false);return;}
    if(!panel.raw_available()){panel.calibration_status(L"物理鼠标未接入，无法区分两路输入",false);return;}
    if(automatic&&!panel.output_armed()){panel.calibration_status(L"程序标定需要开启前台输入授权",false);return;}
    pair.calibration_start(folder);start={};active=true;program=automatic;confirmed=false;remaining=0;samples=0;ages.clear();
    const auto duration=std::to_wstring(calibration_seconds)+L" 秒";
    panel.calibration_status(program?L"站定，准星右上方留清晰建筑\n回游戏按开关键，自动移动 "+duration
                                    :L"准星右上方留清晰建筑，回游戏\n左右、上下交替移动鼠标 "+duration,true);
  }
  bool process(PairDetector& pair,PreviewWindow& panel,const Frame& frame,Time ready,Time read,
               const SyncFrame& row,const std::function<void()>& persist){
    if(program&&!confirmed)return false;
    if(start==Time{})start=ready;
    const auto ms=[](Time t){return std::chrono::duration<double,std::milli>(t.time_since_epoch()).count();};
    const double elapsed=ms(ready)-ms(start);
    pair.calibration_sample(frame,ms(ready),ms(read),row);
    if(program && frame.present_age_ms>=0)ages.push_back(frame.present_age_ms);
    ++samples;
    if(elapsed<calibration_seconds*1000){
      const int left=calibration_seconds-int(elapsed/1000);
      if(left!=remaining){
        remaining=left;
        const std::wstring tip=program?L"请站定，再按开关键停止":L"右上方保持建筑，左右上下移动";
        panel.calibration_status(tip+L"\n剩余 "+std::to_wstring(left)+L" 秒",true);
      }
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
    if(program){
      // Shared timing: do not replace a working channel with a partial fit.
      if(fit[4]>0 && fit[5]>0){
        apply(4,"auto",L" 程序",candidate.automatic);
        candidate.reference_ms=0;
        if(ages.size()*2>=static_cast<size_t>(samples)){
          auto mid=ages.begin()+ages.size()/2;
          std::nth_element(ages.begin(),mid,ages.end());
          if(*mid<=96)candidate.reference_ms=static_cast<float>(*mid);
        }
        next.set("camera","auto_age_ms",std::to_string(candidate.reference_ms));
      }
    }
    else apply(0,"hand",L" 手动",candidate.hand);
    if(!changed.empty()){
      std::swap(next,config);
      try{persist();}catch(...){std::swap(next,config);throw;}
      camera=candidate;
    }
    const std::wstring result=changed.empty()?L"有效移动不足，已保留原值":L"已保存："+changed;
    panel.calibration_status(result+L"\n共采集 "+std::to_wstring(samples)+L" 帧",false);
    active=false;return true;
  }
 private:
  int remaining{};
};
}
