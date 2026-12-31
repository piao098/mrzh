// Offline only: no input or window APIs. Consume timestamped observations
// from scripts/feedback.py; replay the production controller and quantizer.
#include "core.hpp"
#include "feedback.hpp"
#include "sync.hpp"
#include <iostream>
#include <string_view>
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

// Apply the change in camera travel relative to logged sends, reanchoring
// at each new target segment. No screen capture, mouse or window APIs.
struct Response {
  double center,width,gain;
  double travel(double age) const {
    return gain*std::clamp((age-center)/width+.5,0.,1.);
  }
};
struct Difference {double sent; XY counts;};
static int closed_loop(float y_scale){
  std::array<Response,2> model{};
  for(auto& m:model)if(!(std::cin>>m.center>>m.width>>m.gain)||m.width<=0)return 1;
  int mode;
  float sensitivity,boost,smoothing;
  if(!(std::cin>>mode>>sensitivity>>boost>>smoothing))return 1;
  const auto path=static_cast<AimmyPath>(mode);
  AimmyPointerMotion controller(path,sensitivity,true,smoothing,boost,2.f);
  RelativeMotionAccumulator output;
  SentMotion history;
  SyncTrack track;
  std::vector<Difference> changes;
  double ready,sent,dt,x,y;
  int active,armed;
  XY logged;
  while(std::cin>>active>>armed>>ready>>sent>>dt>>x>>y>>logged[0]>>logged[1]){
    if(!active){
      track.reset();controller.reset();output.reset();changes.clear();
      if(!armed||!uses_budget(path))history.reset();
      std::cout<<"0 0 0 0 0\n";
      continue;
    }
    for(const auto& d:changes){
      x+=model[0].travel(ready-d.sent)*d.counts[0];
      y+=model[1].travel(ready-d.sent)*d.counts[1];
    }
    const SentMotion::XY e{float(x),float(y)};
    SentMotion::XY raw{};
    SentMotion::Budget budget{tick(ready),e,uses_close_range(path)};
    if(path==AimmyPath::sync){
      SyncFrame row;row.automatic=history.sample(tick(ready),{});
      const Detection d{e[0],e[1],e[0],e[1],1.f,1};
      // One logged point only: isolate control, without re-selecting targets.
      if(track.update({d},{},1,true,112,tick(ready),50,row)){
        raw=row.drive(controller,{},float(dt*.001),y_scale);budget=row.budget(tick(ready),{});
      }else{controller.reset();output.reset();}
    }else raw=controller.output(e[0],e[1],float(dt*.001),0,0,history.unseen(tick(ready)),y_scale);
    const auto requested=output.step(raw[0],raw[1],1,200);
    const auto result=uses_budget(path)?history.limit(budget,requested):requested;
    if(result[0]||result[1])history.record(tick(sent),result);
    if(logged!=result)changes.push_back({sent,{logged[0]-result[0],logged[1]-result[1]}});
    std::cout<<x<<' '<<y<<' '<<result[0]<<' '<<result[1]<<' '<<(requested!=result)<<'\n';
  }
  return std::cin.eof()?0:1;
}

int main(int argc,char** argv){
  std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
  if(argc>=2&&std::string_view(argv[1])=="--closed")return closed_loop(argc==3?std::stof(argv[2]):.74f);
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
