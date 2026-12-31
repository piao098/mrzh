#include "sync.hpp"
#include "probe.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <numeric>
#include <vector>
#include <string_view>

// Closed loop, no OS input. Run both controllers against the same target,
// manual movement and simulated camera, not the output from the other run.
int main(int argc,char** argv){
  using namespace mrzh;
  using namespace std::chrono;
  if(argc==2 && std::string_view(argv[1])=="--probe"){
    Probe test;
    Probe::Totals sent{};test.start(sent);
    int last=0;
    for(int ms=0;ms<=Probe::duration_ms;ms+=8){
      std::cout<<ms<<' '<<ms+3<<' '<<sent[0]<<' '<<sent[1]<<' '<<last<<'\n';
      const auto move=test.step(ms,sent,false);
      if(move[0]||move[1])last=ms+4;
      for(int a=0;a<2;++a)sent[a]+=move[a];
    }
    return sent==Probe::Totals{}?0:1;
  }
  // Replay only observed points and camera increments, without generating
  // inputs. This measures extrapolation error, not a new closed-loop run.
  if(argc==2 && std::string_view(argv[1])=="--observe"){
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    SyncTrack track;
    MotionHints hints;
    SentMotion::XY camera{};
    int restart,gap,held,fresh;
    double ms;float x,y,cx,cy;
    while(std::cin>>restart>>ms>>x>>y>>cx>>cy>>gap>>held>>fresh){
      if(restart){track.reset();camera={};hints={};}
      const auto now=SentMotion::Time{}+microseconds(std::llround(ms*1000));
      camera[0]+=cx;camera[1]+=cy;
      SyncFrame z;z.automatic.visible=camera;z.keys=hints.sample(held,now);z.fresh=fresh!=0;
      Detection d{x,y,x,y,1.f,1,BadgeCenters{0,0,gap,0}};
      track.update({d},{},1,true,112,now,50,z);
      std::cout<<z.state<<' '<<z.lead[0]<<' '<<z.lead[1]<<' '<<z.key_cut[0]<<' '<<z.key_cut[1]<<'\n';
    }
    return std::cin.eof()?0:1;
  }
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
