#include <cassert>
#include <cmath>
#include <iostream>
#include "core.hpp"
int main(){
  const mrzh::Detection a{0,0,10,10,0.9F,0}, b{1,1,11,11,0.8F,0}, body{0,0,10,10,0.95F,1};
  assert(mrzh::nms({a,b,body},0.4F).size()==2);
  auto selected=mrzh::select_target({body,a},5,5,0); assert(selected&&selected->class_id==0);
  mrzh::PDController controller(0.3F,0.1F,20,1); assert(std::abs(controller.step(100,0.016F))<=20);
  mrzh::KalmanTracker tracker(18,12); tracker.update(100,100,0.016F); auto point=tracker.update(102,101,0.016F); assert(std::isfinite(point[0])&&std::isfinite(point[1]));
  std::cout<<"mrzh_core_tests passed\n";
}
