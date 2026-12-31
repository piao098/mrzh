// Simulated output for legacy, automatic square and extended portrait regions.
#include "pair_detector.hpp"
#include <algorithm>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) try {
  _setmode(_fileno(stdin), _O_BINARY);
  mrzh::PairDetector detector;
  mrzh::TargetLock lock;
  mrzh::AimmyPointerMotion motion(mrzh::AimmyPath::axis_exponential, .8F, true, .4F, 9.9F);
  const bool steady=argc>1 && std::string_view(argv[1])=="--steady";
  const bool calibration=steady && argc>2 && std::string_view(argv[2])=="--check-camera";
  if(calibration)detector.calibration_start("runs");
  const bool context=argc>1 && std::string_view(argv[1])=="--context";
  const bool wide=argc>1 && std::string_view(argv[1])=="--wide";
  const int side=context?std::max(1,mrzh::pair_capture_size-
      2*mrzh::pair_margin.pixels(mrzh::pair_margin.x,1440)):640;
  const mrzh::PairFocus focus{steady?512:side,steady?360:wide?768:side};
  const int capture_size=(steady||wide)?1280:context?mrzh::pair_capture_size:640;
  mrzh::Frame frame{capture_size,capture_size,{}};
  frame.bgra.resize(frame.width*frame.height*4);
  int index=0;
  while (true) {
    auto bytes = std::fread(frame.bgra.data(),1,frame.bgra.size(),stdin);
    if (!bytes && std::feof(stdin)) {
      if(calibration && index){
        const auto fit=detector.calibration_finish();
        for(auto x:fit)if(x!=0)return 3; // no mouse events in the boundary check
      }
      return 0;
    }
    if (bytes != frame.bgra.size()) return 2;
    if(calibration){detector.calibration_sample(frame,8.*index,8.*index+3,{});++index;}
    double ms{};
    auto points=detector.infer(frame,1440,.79F,.64F,ms,focus);
    auto target=lock.select(points,capture_size*.5F,capture_size*.5F,1,true,200);
    int x=-1, y=-1;
    std::array<int,2> delta{};
    if (target) {
      x=int(target->center_x()); y=int(target->center_y());
      delta=motion.step(x-capture_size*.5F,y-capture_size*.5F,
                        x-capture_size*.5F,y-capture_size*.5F,1.f/60);
    } else motion.reset();
    std::cout<<points.size()<<','<<x<<','<<y<<','<<delta[0]<<','<<delta[1]<<','<<ms<<std::endl;
  }
} catch (const std::exception& ex) {
  std::cerr<<ex.what()<<'\n';
  return 1;
}
