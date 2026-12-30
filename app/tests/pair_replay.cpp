// Test only: compare the centered 640px legacy focus with the 1000px fitted focus.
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
  const bool context=argc>1 && std::string_view(argv[1])=="--context";
  const auto margin=context?mrzh::pair_margin:mrzh::CaptureMargin{};
  const int focus=context?mrzh::pair_focus_size:640;
  const int mx=margin.pixels(margin.x,1440);
  const int my=std::min(margin.pixels(margin.y,1440),(1440-focus)/2);
  mrzh::Frame frame{focus+2*mx,focus+2*my,{}};
  frame.bgra.resize(frame.width*frame.height*4);
  while (true) {
    auto bytes = std::fread(frame.bgra.data(),1,frame.bgra.size(),stdin);
    if (!bytes && std::feof(stdin)) return 0;
    if (bytes != frame.bgra.size()) return 2;
    double ms{};
    auto points=detector.infer(frame,1440,.79F,.64F,ms,focus);
    auto target=lock.select(points,focus*.5F+mx,focus*.5F+my,1,true,200);
    int x=-1, y=-1;
    std::array<int,2> delta{};
    if (target) {
      x=int(target->center_x())-mx; y=int(target->center_y())-my;
      delta=motion.step(x-focus*.5F,y-focus*.5F,x-focus*.5F,y-focus*.5F,1.f/60);
    } else motion.reset();
    std::cout<<points.size()<<','<<x<<','<<y<<','<<delta[0]<<','<<delta[1]<<','<<ms<<std::endl;
  }
} catch (const std::exception& ex) {
  std::cerr<<ex.what()<<'\n';
  return 1;
}
