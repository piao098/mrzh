// Offline only: no input or window APIs. Consume timestamped observations
// from scripts/feedback.py; replay the production controller and quantizer.
#include "core.hpp"
#include "feedback.hpp"
#include <iostream>
#include <vector>

using namespace mrzh;
using XY=std::array<int,2>;
using Millis=std::chrono::duration<double,std::milli>;
static SentMotion::Time tick(double ms) {
  return SentMotion::Time(std::chrono::duration_cast<SentMotion::Time::duration>(Millis(ms)));
}

struct Trial {
  AimmyPointerMotion controller;
  RelativeMotionAccumulator output;
  SentMotion history;
  void run(bool enabled,bool restart,double ready,double sent,float dt,float x,float y) {
    (void)restart;
    if(!enabled){
      controller.reset();output.reset();history.reset();
      std::cout<<" 0 0 0 0";
      return;
    }
    const auto raw=controller.step(x,y,x,y,dt,0,0,history.unseen(tick(ready)));
    const auto move=output.step(static_cast<float>(raw[0]),raw[1]*.74f,1,200);
    if(move[0]||move[1])history.record(tick(sent>0?sent:ready),move);
    std::cout<<' '<<x<<' '<<y<<' '<<move[0]<<' '<<move[1];
  }
};

int main(){
  std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
  float sensitivity,boost,smoothing;
  if(!(std::cin>>sensitivity>>boost>>smoothing))return 1;
  std::vector<Trial> trials;
  for(int mode=0;mode<3;++mode){
    AimmyPointerMotion motion(mode==2?AimmyPath::feedback:AimmyPath::axis_exponential,
        mode?sensitivity:.8f,true,mode?smoothing:.4f,mode?boost:9.9f,2.f);
    trials.push_back({motion,{},{}});
  }
  int active,restart;
  double ready,sent;
  float dt,x,y;
  while(std::cin>>active>>restart>>ready>>sent>>dt>>x>>y){
    for(auto& t:trials)t.run(active,restart,ready,sent,dt*.001f,x,y);
    std::cout<<'\n';
  }
  return std::cin.eof()?0:1;
}
