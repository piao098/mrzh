// Offline, one recorded candidate per observation. Unlike --policy this
// recomputes velocity, lead and pending motion using the production tracker.
#include "sync.hpp"
#include "imm.hpp"
#include <iostream>
#include <string_view>

using namespace mrzh;
static SentMotion::Time tick(double ms){
  return SentMotion::Time{}+std::chrono::microseconds(std::llround(ms*1000));
}

static float blend(const SyncFrame& z,int a,const ImmAxis::Estimate& p){
  const float original=z.lead[a];
  const float alternative=float(p.lead)*(1-z.restraint[a])*(1-z.key_cut[a]);
  // A sign conflict must not create an opposite output. After a turn the
  // local trend is more useful than the bank's residual velocity.
  if(original*alternative<0)return 0;
  const float weight=z.near_factor*float(1-p.weights[0]);
  if(!original)return 0;
  return std::lerp(original,alternative,weight);
}

int main(int argc,char** argv){
  std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
  const std::string_view mode=argc>1?argv[1]:"";
  const bool timing=mode=="--timing";
  bool bench=false,badges=false,reversal=false;
  NearPolicy policy=NearPolicy::balanced;
  for(int i=2;i<argc;++i){
    const std::string_view arg=argv[i];
    if(timing && arg=="--bench")bench=true;
    else if(arg=="--badges")badges=true;
    else if(arg=="--turn")reversal=true;
    else if(arg=="--tight")policy=NearPolicy::tight;
    else if(arg=="--hold")policy=NearPolicy::hold;
    else if(arg=="--near2")policy=NearPolicy::near2;
    else return 1;
  }
  std::vector<long long> samples;
  const bool forecast=mode=="--forecast";
  if(!mode.empty() && !timing && !forecast && mode!="--imm" &&
     mode!="--blend" && mode!="--assist")return 1;
  std::array<ImmAxis,2> model;
  SentMotion::Response estimate,scene;
  for(auto* r:{&estimate,&scene})
    if(!(std::cin>>r->scale[0]>>r->scale[1]>>r->delay_ms>>r->spread_ms))return 1;
  float clock_weight=0;
  Camera control,simulation;
  control.automatic=estimate;simulation.automatic=scene;
  if(timing && !(std::cin>>control.age_weight>>simulation.age_weight>>clock_weight))return 1;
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
    double age=-1;
    if(timing && !(std::cin>>age))return 1;
    bool ring=false;
    if(badges && !(std::cin>>ring))return 1;
    const auto actual=simulation.for_frame(age);
    const auto before=logged.sample(now,actual),after=trial.sample(now,actual);
    const auto start=bench?std::chrono::steady_clock::now():SentMotion::Time{};
    if(state!=SyncFrame::continued){
      track.reset();controller.reset();counts.reset();
      for(int a=0;a<2;++a)anchor[a]=before.visible[a]-after.visible[a];
    }
    for(int a=0;a<2;++a)error[a]+=before.visible[a]-after.visible[a]-anchor[a];
    const auto response=control.for_frame(age,clock_weight==2?track.timing_weight():1.f);
    SyncFrame z;
    z.policy=policy;
    z.hand.visible=hand;z.hand.pending=pending;
    // In older traces only X is dash-only; Y may also include a jump.
    z.keys.hint.fill(hint[0]);
    if(!forecast)z.automatic=trial.sample(now,response);
    Detection point{error[0],error[1],error[0],error[1],1,1,BadgeCenters{0,0,gap,0}};
    point.badges->ring=ring;
    const auto observed=track.observation(now,clock_weight?response.delay_ms-estimate.delay_ms:0.f);
    const bool selected=track.update({point},{},1,true,112,observed,estimate.delay_ms,z).has_value();
    if(!mode.empty() && !timing){
      // Forecast input contains recorded cumulative camera motion in hand.
      // In closed loop use the simulated camera instead.
      const auto begin=std::chrono::steady_clock::now();
      ImmAxis::Estimate prediction[2];
      for(int a=0;a<2;++a)
        prediction[a]=model[a].update(error[a]+z.hand.visible[a]+z.automatic.visible[a],
            z.state==SyncFrame::continued?z.age_ms:0,estimate.delay_ms,reversal);
      const auto elapsed=std::chrono::steady_clock::now()-begin;
      if(forecast){
        std::cout<<selected<<' '<<z.lead[0]<<' '<<z.lead[1]<<' '<<prediction[0].lead<<' '<<prediction[1].lead;
        for(const auto& p:prediction)for(double w:p.weights)std::cout<<' '<<w;
        std::cout<<' '<<std::chrono::duration<double,std::nano>(elapsed).count()
                 <<' '<<blend(z,0,prediction[0])<<' '<<blend(z,1,prediction[1])<<'\n';
        continue;
      }
      for(int a=0;a<2;++a){
        float lead=mode=="--blend"?blend(z,a,prediction[a]):
                         float(prediction[a].lead)*(1-z.restraint[a])*(1-z.key_cut[a]);
        if(mode=="--assist"){
          if(a==0 || z.pursuit[a]<=0 || lead*error[a]<=0 || z.lead[a]*error[a]<0)continue;
          lead=std::lerp(z.lead[a],lead,z.pursuit[a]);
        }
        if(lead==z.lead[a])continue;
        z.lead[a]=lead;
        z.velocity[a]=z.lead[a]/estimate.delay_ms;
        const float requested=error[a]+z.lead[a];
        z.command[a]=requested*error[a]<0 && std::abs(error[a])>2?0:requested;
      }
    }
    SentMotion::Counts move{};
    if(selected){
      const float interval=z.state==SyncFrame::continued?z.age_ms:dt;
      auto raw=z.drive(controller,estimate,.001f*interval,1);
      move=trial.limit(z.budget(now,estimate,response),counts.step(raw[0],raw[1],1,200));
    }else{controller.reset();counts.reset();}
    if(move!=SentMotion::Counts{})trial.record(tick(sent),move);
    if(bench)samples.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now()-start).count());
    if(old!=SentMotion::Counts{})logged.record(tick(sent),old);
    std::cout<<error[0]<<' '<<error[1]<<' '<<move[0]<<' '<<move[1]<<' '<<selected<<'\n';
  }
  if(!samples.empty()){
    double total=0;
    for(auto ns:samples)total+=ns;
    std::sort(samples.begin(),samples.end());
    std::cerr<<"control_ns mean="<<total/samples.size()<<" p95="<<samples[samples.size()*95/100]<<'\n';
  }
  return std::cin.eof()?0:1;
}
