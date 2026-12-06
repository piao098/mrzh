#include <cassert>
#include <cmath>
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
  mrzh::KalmanTracker tracker(18,12); tracker.update(100,100,0.016F); auto point=tracker.update(102,101,0.016F); assert(std::isfinite(point[0])&&std::isfinite(point[1]));
  mrzh::ToggleLatch toggle;assert(!toggle.enabled());assert(toggle.update(true)&&toggle.enabled());assert(!toggle.update(true)&&toggle.enabled());assert(!toggle.update(false)&&toggle.enabled());assert(toggle.update(true)&&!toggle.enabled());
  mrzh::RelativeMotionAccumulator motion;auto limited=motion.step(100,-100,1,12);assert(limited[0]==12&&limited[1]==-12);motion.reset();auto fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==0&&fractional[1]==0);fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==0&&fractional[1]==0);fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==1&&fractional[1]==1);
  const std::filesystem::path config_path="mrzh_test_config.ini";{std::ofstream seed(config_path);seed<<"[model]\nconfidence = 0.45\n";}mrzh::Config config(config_path.string());config.set("model","confidence","0.61");config.set("control","kp_x","0.33");config.set("hotkey","key","119");config.save(config_path.string());mrzh::Config loaded(config_path.string());assert(std::abs(loaded.get_float("model","confidence",0)-0.61F)<0.001F);assert(std::abs(loaded.get_float("control","kp_x",0)-0.33F)<0.001F);assert(loaded.get_int("hotkey","key",0)==119);std::filesystem::remove(config_path);
  std::cout<<"mrzh_core_tests passed\n";
}
