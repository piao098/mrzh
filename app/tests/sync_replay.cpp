#include "sync.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <numeric>
#include <vector>

// Closed loop, no OS input. Run both controllers against the same target,
// manual movement and simulated camera, not the output from the other run.
int main(){
  using namespace mrzh;
  using namespace std::chrono;
  for(int scene=0;scene<6;++scene)for(bool sync:{false,true}){
    AimmyPointerMotion controller(sync?AimmyPath::sync:AimmyPath::rapid,.68f,true,1,4,2);
    SentMotion hand,automatic;
    SyncTrack track;
    RelativeMotionAccumulator counts;
    float position=scene==0?16.f:0.f;
    std::vector<double> errors,cost;
    int travel=0;
    for(int i=0;i<1000;++i){
      const auto now=SentMotion::Time{}+milliseconds(i*8);
      if(scene==1 || scene==2)position+=4;
      if(scene==2)hand.record(now,{8,0},true);
      if(scene==5)position+=4;
      if(scene==3)position+=(i/20)%2?-4:4;
      if(scene==4)position=(i%2)?2.f:-2.f;
      SentMotion::Response actual;
      if(scene==5){actual.delay_ms=56.f;actual.scale[0]=.6f;}
      const auto sample=automatic.sample(now,actual),manual=hand.sample(now,{});
      const float x=position-sample.visible[0]-manual.visible[0]+(scene==5?std::sin(i*2.f)*1.5f:0.f);
      const std::vector<Detection> points{{x,0,x,0,1,1}};
      const auto start=steady_clock::now();
      SentMotion::XY output;
      SentMotion::Budget budget{now,{x,0},true};
      if(sync){
        SyncFrame z;z.automatic=automatic.sample(now,{});z.hand=hand.sample(now,{});
        if(!track.update(points,{},1,true,112,now,50,z))return 1;
        output=z.drive(controller,{},.008f,1);budget=z.budget(now,{});
      }else output=controller.output(x,0,.008f,0,0,automatic.unseen(now),1);
      auto delta=automatic.limit(budget,counts.step(output[0],output[1],1,200));
      if(delta[0])automatic.record(now,delta);
      const auto stop=steady_clock::now();
      if(i>=40){errors.push_back(std::abs(x));travel+=std::abs(delta[0]);cost.push_back(duration<double,std::micro>(stop-start).count());}
    }
    const auto mean=[](const auto& v){return std::accumulate(v.begin(),v.end(),0.)/v.size();};
    std::sort(errors.begin(),errors.end());std::sort(cost.begin(),cost.end());
    std::cout<<scene<<' '<<(sync?"sync":"rapid")<<" px_mean="<<mean(errors)<<" p95="<<errors[912]<<" sent_abs="<<travel
      <<" us_mean="<<mean(cost)<<" p95="<<cost[912]<<'\n';
  }
}
