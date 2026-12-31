// Offline, one recorded candidate per observation. Unlike --policy this
// recomputes velocity, lead and pending motion using the production tracker.
#include "sync.hpp"
#include <iostream>

using namespace mrzh;
static SentMotion::Time tick(double ms){
  return SentMotion::Time{}+std::chrono::microseconds(std::llround(ms*1000));
}

int main(){
  std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
  SentMotion::Response estimate,scene;
  for(auto* r:{&estimate,&scene})
    if(!(std::cin>>r->scale[0]>>r->scale[1]>>r->delay_ms>>r->spread_ms))return 1;
  AimmyPointerMotion controller(AimmyPath::sync,.68f,true,1,4,2);
  RelativeMotionAccumulator counts;
  SyncTrack track;
  SentMotion logged,trial;
  SentMotion::XY anchor{},error{},hand{},pending{},hint{};
  SentMotion::Counts old{};
  double ready,sent;float dt;int state,gap;
  while(std::cin>>state>>ready>>sent>>dt>>gap>>error[0]>>error[1]
        >>hand[0]>>hand[1]>>pending[0]>>pending[1]>>hint[0]>>hint[1]>>old[0]>>old[1]){
    const auto now=tick(ready);
    const auto before=logged.sample(now,scene),after=trial.sample(now,scene);
    if(state!=SyncFrame::continued){
      track.reset();controller.reset();counts.reset();
      for(int a=0;a<2;++a)anchor[a]=before.visible[a]-after.visible[a];
    }
    for(int a=0;a<2;++a)error[a]+=before.visible[a]-after.visible[a]-anchor[a];
    SyncFrame z;
    z.hand.visible=hand;z.hand.pending=pending;z.keys.hint=hint;
    z.automatic=trial.sample(now,estimate);
    Detection point{error[0],error[1],error[0],error[1],1,1,BadgeCenters{0,0,gap,0}};
    const bool selected=track.update({point},{},1,true,112,now,estimate.delay_ms,z).has_value();
    SentMotion::Counts move{};
    if(selected){
      const float interval=z.state==SyncFrame::continued?z.age_ms:dt;
      auto raw=z.drive(controller,estimate,.001f*interval,1);
      move=trial.limit(z.budget(now,estimate),counts.step(raw[0],raw[1],1,200));
    }else{controller.reset();counts.reset();}
    if(move!=SentMotion::Counts{})trial.record(tick(sent),move);
    if(old!=SentMotion::Counts{})logged.record(tick(sent),old);
    std::cout<<error[0]<<' '<<error[1]<<' '<<move[0]<<' '<<move[1]<<' '<<selected<<'\n';
  }
  return std::cin.eof()?0:1;
}
