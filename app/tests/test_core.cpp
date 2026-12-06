#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <algorithm>
#include <cmath>
#include <deque>
#include <iostream>
#include <filesystem>
#include <fstream>
#include "config.hpp"
#include "core.hpp"
int main(){
  const mrzh::Detection a{0,0,10,10,0.9F,0}, b{1,1,11,11,0.8F,0}, body{0,0,10,10,0.95F,1};
  assert(mrzh::nms({a,b,body},0.4F).size()==2);
  auto selected=mrzh::select_target({body,a},5,5,0); assert(selected&&selected->class_id==0);
  assert(mrzh::should_close_from_escape(false,true,true,false));assert(!mrzh::should_close_from_escape(false,true,false,false));assert(!mrzh::should_close_from_escape(true,true,true,false));assert(!mrzh::should_close_from_escape(false,true,true,true));
  mrzh::PDController controller(0.3F,0.1F,20,1); assert(std::abs(controller.step(100,0.016F))<=20);
  int worst_response_frames=0;for(const float plant_gain:{0.5F,1.0F,1.5F})for(const int delay_frames:{0,1,2,3}){mrzh::ResponseController fast(15,0.5F,0.5F,400,1.5F,1);float error=320;int applied=0,frames=0;std::deque<int> delayed(static_cast<size_t>(delay_frames),0);for(;frames<24&&std::abs(error)>1.5F;++frames){const float raw=fast.step(error,0.006F,applied);applied=static_cast<int>(std::clamp(raw,-160.0F,160.0F));int plant_input=applied;if(delay_frames>0){delayed.push_back(applied);plant_input=delayed.front();delayed.pop_front();}error-=plant_gain*plant_input;}std::cout<<"response gain="<<plant_gain<<" delay="<<delay_frames<<" frames="<<frames<<" error="<<error<<'\n';assert(std::abs(error)<=1.5F);worst_response_frames=std::max(worst_response_frames,frames);}
  mrzh::TargetLock lock;const mrzh::Detection first{190,190,210,210,0.9F,0},other{490,190,510,210,0.9F,0};auto locked=lock.select({first,other},320,200,0,true,120);assert(locked&&locked->center_x()==200);const mrzh::Detection moved{220,190,240,210,0.9F,0},center_decoy{300,190,320,210,0.8F,0};locked=lock.select({moved,center_decoy},320,200,0,true,120);assert(locked&&locked->center_x()==230);
  mrzh::KalmanTracker tracker(18,12); tracker.update(100,100,0.016F); auto point=tracker.update(102,101,0.016F); assert(std::isfinite(point[0])&&std::isfinite(point[1]));
  mrzh::ToggleLatch toggle;assert(!toggle.enabled());assert(toggle.update(true)&&toggle.enabled());assert(!toggle.update(true)&&toggle.enabled());assert(!toggle.update(false)&&toggle.enabled());assert(toggle.update(true)&&!toggle.enabled());
  mrzh::RelativeMotionAccumulator motion;auto limited=motion.step(100,-100,1,12);assert(limited[0]==12&&limited[1]==-12);motion.reset();auto fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==0&&fractional[1]==0);fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==0&&fractional[1]==0);fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==1&&fractional[1]==1);
  const std::filesystem::path config_path="mrzh_test_config.ini";{std::ofstream seed(config_path);seed<<"[model]\nconfidence = 0.45\n";}mrzh::Config config(config_path.string());config.set("model","confidence","0.61");config.set("control","kp_x","0.33");config.set("hotkey","key","119");config.save(config_path.string());mrzh::Config loaded(config_path.string());assert(std::abs(loaded.get_float("model","confidence",0)-0.61F)<0.001F);assert(std::abs(loaded.get_float("control","kp_x",0)-0.33F)<0.001F);assert(loaded.get_int("hotkey","key",0)==119);std::filesystem::remove(config_path);
  std::cout<<"mrzh_core_tests passed; worst_response_frames="<<worst_response_frames<<" at 6ms/frame\n";
}
