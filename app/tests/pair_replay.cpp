// Test only: read 640x640 BGRA crops from standard input. No mouse or desktop APIs.
#include "pair_detector.hpp"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <iostream>

int main() try {
  _setmode(_fileno(stdin), _O_BINARY);
  mrzh::PairDetector detector;
  mrzh::TargetLock lock;
  mrzh::AimmyPointerMotion motion(mrzh::AimmyPath::axis_exponential, .8F, true, .4F, 9.9F);
  mrzh::Frame frame{640,640,{}};
  frame.bgra.resize(640*640*4);
  while (true) {
    auto bytes = std::fread(frame.bgra.data(),1,frame.bgra.size(),stdin);
    if (!bytes && std::feof(stdin)) return 0;
    if (bytes != frame.bgra.size()) return 2;
    double ms{};
    auto points=detector.infer(frame,1440,.79F,.64F,ms);
    auto target=lock.select(points,320,320,1,true,200);
    int x=-1, y=-1;
    std::array<int,2> delta{};
    if (target) {
      x=int(target->center_x()); y=int(target->center_y());
      delta=motion.step(x-320.f,y-320.f,x-320.f,y-320.f,1.f/60);
    } else motion.reset();
    std::cout<<points.size()<<','<<x<<','<<y<<','<<delta[0]<<','<<delta[1]<<','<<ms<<std::endl;
  }
} catch (const std::exception& ex) {
  std::cerr<<ex.what()<<'\n';
  return 1;
}
