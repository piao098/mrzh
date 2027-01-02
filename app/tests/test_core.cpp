#ifdef NDEBUG
#undef NDEBUG
#endif
#include <atomic>
#include <cassert>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <thread>
#include <windows.h>
#include "config.hpp"
#include "core.hpp"
#include "hotkey.hpp"
#include "repeat.hpp"
#include "mouse_output.hpp"
#include "trace.hpp"
int main(){
  {
    mrzh::RepeatKeys keys;
    HWND game=reinterpret_cast<HWND>(1);
    RAWINPUT space{},side{};
    space.header={RIM_TYPEKEYBOARD,sizeof(RAWINPUT),reinterpret_cast<HANDLE>(2)};
    space.data.keyboard.VKey=VK_SPACE;
    side.header={RIM_TYPEMOUSE,sizeof(RAWINPUT),reinterpret_cast<HANDLE>(3)};
    side.data.mouse.usButtonFlags=RI_MOUSE_BUTTON_5_DOWN;
    std::vector<int> sent;
    auto emit=[&](const INPUT& e){
      if(e.type==INPUT_KEYBOARD){
        assert(e.ki.wScan==0x39 && (e.ki.dwFlags&KEYEVENTF_SCANCODE));
        sent.push_back(e.ki.dwFlags&KEYEVENTF_KEYUP?-1:1);
      }else{
        assert(e.mi.mouseData==XBUTTON2);
        sent.push_back(e.mi.dwFlags==MOUSEEVENTF_XUP?-2:2);
      }
      return true;
    };
    auto tick=[&](int t){keys.tick(t,game,VK_XBUTTON1,emit);};
    keys.configure(true,true,100,150);
    assert(keys.hold_threshold()==150);
    keys.input(space,game,0);
    space.data.keyboard.Flags=RI_KEY_BREAK;
    keys.input(space,game,80);
    tick(149);assert(sent.empty()); // A short press never creates synthetic input.
    tick(300);assert(sent.empty()&&keys.space_short_count()==1);
    side.data.mouse.usButtonFlags=RI_MOUSE_BUTTON_5_DOWN;
    keys.input(side,game,1000);
    tick(1149);assert(sent.empty());
    tick(1150);assert((sent==std::vector<int>{-2}));
    tick(1180);assert((sent==std::vector<int>{-2,2}));
    auto synthetic=space;
    synthetic.data.keyboard.Flags=RI_KEY_BREAK;
    synthetic.data.keyboard.ExtraInformation=mrzh::mouse_signature;
    keys.input(synthetic,game,1181); // Program release must not cancel the physical hold.
    tick(1250);assert((sent==std::vector<int>{-2,2,-2}));
    tick(1280);assert((sent==std::vector<int>{-2,2,-2,2}));
    side.data.mouse.usButtonFlags=RI_MOUSE_BUTTON_5_UP;
    keys.input(side,game,1300);
    tick(1500);assert(keys.side_count()==2&&keys.side_long_count()==1);
    // A physical release during the hold gate cancels without a synthetic event.
    side.data.mouse.usButtonFlags=RI_MOUSE_BUTTON_5_DOWN;
    keys.input(side,game,2000);
    tick(2149);assert(sent.size()==4);
    side.data.mouse.usButtonFlags=RI_MOUSE_BUTTON_5_UP;
    keys.input(side,game,2149);
    tick(2300);assert(sent.size()==4&&keys.side_short_count()==1);
    // Focus loss cancels the pending repeat; a held key must be released and
    // pressed again before it can qualify as a new long press.
    keys.input(side,game,3000);
    keys.tick(3200,nullptr,VK_XBUTTON1,emit);
    side.data.mouse.usButtonFlags=RI_MOUSE_BUTTON_5_UP;
    keys.input(side,nullptr,3210);
    side.data.mouse.usButtonFlags=RI_MOUSE_BUTTON_5_DOWN;
    keys.input(side,game,3220);
    keys.tick(3370,game,VK_XBUTTON1,emit);
    assert(sent.size()==5&&sent.back()==-2);
    keys.tick(3400,game,VK_XBUTTON1,[](const INPUT&){return false;});
    assert(keys.failures()==1);
    std::cout<<"repeat: short gate, long transition, concurrent feedback, focus and stall passed\n";
  }
  {
    using namespace mrzh;
    using namespace std::chrono;
    Frame previous_crop,current_crop;
    previous_crop.bgra.resize(6400);current_crop=previous_crop;
    assert(current_crop.same_crop(previous_crop));
    current_crop.bgra.back()=1;
    assert(!current_crop.same_crop(previous_crop));
    SyncTrack track;
    auto point=[](float x,int gap=200){return Detection{x,0,x,0,1,1,BadgeCenters{0,0,gap,0}};};
    SyncFrame z;
    auto step=[&](int t,std::vector<Detection> candidates){
      z={};return track.update(candidates,{0,0},1,true,112,SentMotion::Time{}+milliseconds(t),50,z);
    };
    assert(step(0,{point(20),point(-50)})->center_x()==20);
    assert(step(8,{point(25),point(0)})->center_x()==25);
    assert(step(16,{point(30)}));assert(step(24,{point(35)}));assert(z.lead[0]>0);
    assert(step(32,{point(29)}));assert(z.lead[0]==0);
    for(int t=36;t<72;t+=4)assert(!step(t,{point(-110),point(27,350)}));
    assert(step(72,{point(29),point(-110)})->center_x()==29);
    assert(z.state==SyncFrame::resumed && z.lead[0]==0);
    assert(!step(80,{point(25),point(33)}));assert(z.state==SyncFrame::ambiguous);
    assert(step(172,{point(-110)})->center_x()==-110 && z.state==SyncFrame::acquired);
    track.reset();
    SentMotion hand,automatic;
    const auto now=SentMotion::Time{};
    hand.record(now,{20,0},true);automatic.record(now,{10,0});
    for(int i=0;i<12;++i){
      const auto t=now+milliseconds(i*8);
      z={};z.hand=hand.sample(t,{});z.automatic=automatic.sample(t,{});
      assert(track.update({point(15-z.hand.visible[0]-z.automatic.visible[0])},{},1,true,112,t,50,z));
      assert(std::abs(z.velocity[0])<1e-4f);
      if(!i)assert(automatic.limit(z.budget(t,{}),{30,0})[0]==0);
    }
    assert(z.command[0]==0 && z.pending()[0]==0);
    // A short, low-gain calibration must not re-open the output window.
    {
      const SentMotion::Response measured{{.267821f,.360911f},32,30};
      SentMotion sent;
      SyncFrame frame;frame.command={100,0};frame.state=SyncFrame::acquired;
      auto first=sent.limit(frame.budget(now,measured),{200,0});
      assert(first[0]==70);
      sent.record(now,first);
      const auto later=now+milliseconds(38);
      assert(sent.sample(later,measured).visible[0]>12);
      Camera camera;camera.automatic=measured;
      const auto older=camera.for_frame(14);
      assert(camera.for_frame(-1).delay_ms==32 && camera.for_frame(14,0).delay_ms==32);
      assert(older.delay_ms==34 && camera.for_frame(90).delay_ms==38);
      assert(sent.sample(later,older).visible==sent.sample(later-milliseconds(2),measured).visible);
      const auto adjusted=frame.budget(later,measured,older);
      assert(adjusted.response.delay_ms==50 && adjusted.measured.delay_ms==34);
      frame.state=SyncFrame::continued;frame.command={60,0};
      frame.age_ms=12;frame.observe_closing({100,0},frame.command,measured.delay_ms);
      assert(sent.limit(frame.budget(later,measured),{100,0})[0]==0);
      assert(sent.limit(frame.budget(now+milliseconds(65),measured),{100,0})[0]==60);
      const auto slow=SyncFrame::output_response({{.8f,.9f},75,30});
      assert(slow.scale[0]==.8f && slow.delay_ms==75 && slow.spread_ms==30);
    }
    // A fast response cannot spend the initial budget twice. Calibrated
    // approach still respects the 80% cap, even on a short frame.
    {
      const SentMotion::Response fast{{1.686329f,1.146398f},22,30};
      SentMotion sent;
      SyncFrame frame;frame.command={100,100};frame.state=SyncFrame::acquired;
      const auto first=sent.limit(frame.budget(now,fast),{200,200});
      assert(first==SentMotion::Counts({20,30}));
      sent.record(now,first);
      assert(sent.limit(frame.budget(now+milliseconds(8),fast),first)==SentMotion::Counts{});
      assert(sent.limit(frame.budget(now+milliseconds(38),fast),first)==SentMotion::Counts{});
      frame.command={-20,-20};
      assert(sent.limit(frame.budget(now+milliseconds(38),fast),{-4,-4})==SentMotion::Counts{});
      assert(sent.limit(frame.budget(now+milliseconds(60),fast),{-4,-4})==SentMotion::Counts({-4,-4}));
      frame.approach={1,1};
      AimmyPointerMotion c(AimmyPath::sync,.68f,true,1,4,2);
      auto out=frame.drive(c,fast,.004f,1);
      assert(std::abs(out[0]*fast.scale[0]+10.4f)<.001f);
      assert(std::abs(out[1]*fast.scale[1]+16.f)<.001f);
      // Three counts cross the 5 px threshold on X only.
      SyncTrack trial;
      SentMotion turns;
      for(int i=0;i<3;++i){
        const auto t=now+milliseconds(10*i);
        if(i)turns.record(t,i==1?SentMotion::Counts{3,3}:SentMotion::Counts{-3,-3});
        const float d=i==1?-10.f:10.f;
        frame={};frame.automatic=turns.sample(t,fast);
        assert(trial.update({Detection{d,d,d,d,1,1}},{},1,true,112,t,22,frame));
      }
      assert(frame.turn_cut[0]>0 && frame.turn_cut[1]==0);
    }
    // The same unkeyed relative stop should retract more lead at close range.
    float stopped[2]{};
    for(int close_target=0;close_target<2;++close_target){
      track.reset();
      for(int i=0;i<12;++i)assert(step(i*8,{point(i*8.f,close_target?445:200)}));
      assert(track.timing_weight()==float(close_target));
      assert(track.observation(now+milliseconds(89),6)>now+milliseconds(88));
      assert(z.lead[0]==40.f);
      assert(step(96,{point(88,close_target?445:200)}));
      stopped[close_target]=z.lead[0];
      assert(z.state==SyncFrame::continued && z.command[0]>=88);
      assert(step(104,{point(88,close_target?445:200)}));
      assert(z.lead[0]==0.f && z.command[0]==88);
    }
    assert(stopped[1]<2 && stopped[1]<stopped[0]);
    std::cout<<"relative stop, far/near lead="<<stopped[0]<<'/'<<stopped[1]<<" px\n";
    // Isolate distance from centre error and controller history.
    {
      auto request=[&](int gap,SyncFrame::State state,bool ring=false){
        track.reset();
        auto target=point(30,gap);
        target.badges->ring=ring;
        assert(step(0,{target}));
        z.state=state;
        z.command={30,-30};
        AimmyPointerMotion controller(AimmyPath::sync,.68f,true,1,4,2);
        return z.drive(controller,{},.010f,1);
      };
      const auto full=request(460,SyncFrame::continued);
      assert(full[0]>0 && full[1]<0);
      assert(request(320,SyncFrame::continued)==full);
      assert(request(200,SyncFrame::acquired)==full);
      assert(request(200,SyncFrame::resumed)==full);
      assert(request(200,SyncFrame::acquired,true)==full);
      assert(request(200,SyncFrame::resumed,true)==full);
      for(int gap:{200,270,320,340,360,400}){
        const auto base=request(gap,SyncFrame::continued);
        const auto ring=request(gap,SyncFrame::continued,true);
        const float gain=gap<=320?1.03f:gap==340?1.015f:1.f;
        for(int a=0;a<2;++a)assert(std::abs(ring[a]/base[a]-gain)<1e-5f);
      }
      for(int gap:{200,220,270}){
        const auto reduced=request(gap,SyncFrame::continued);
        const float weight=gap==270?.5f:1.f;
        assert(std::abs(reduced[0]/full[0]-(1-.25f*weight))<1e-5f);
        assert(std::abs(reduced[1]/full[1]-(1-.075f*weight))<1e-5f);
      }
    }
    // A brief straight run into the centre is not sustained motion.
    track.reset();
    for(int i=0;i<=3;++i)assert(step(8*i,{point(-12.f+4*i)}));
    assert(z.velocity[0]>0 && z.command[0]==0 && z.restraint[0]==1);
    // At close range only a persistent lag earns extra room. Do not carry
    // it over a crossing, or across a gap in visual observations.
    track.reset();
    for(int i=0;i<=6;++i)assert(step(i*8,{point(40,460)}));
    assert(z.pursuit[0]>.7f && z.pursuit[1]==0);
    assert(step(56,{point(-3,460)}) && z.pursuit[0]==0);
    assert(!step(64,{}));
    assert(step(72,{point(-30,460)}) && z.pursuit[0]==0);
    // A sustained offset accelerates only the lagging axis. The larger
    // request must still be blocked when motion is already in flight.
    {
      track.reset();
      auto ring=point(40,396);
      ring.badges->ring=true;
      auto drive=[&](){
        AimmyPointerMotion controller(AimmyPath::sync,.68f,true,1,4,2);
        return z.drive(controller,{{.267821f,.360911f},32,30},.01f,1)[0];
      };
      for(int t=0;t<=50;t+=10)assert(step(t,{ring}));
      const auto initial=drive();
      assert(z.near_factor==1 && z.catchup_gain[0]>0);
      for(int t=60;t<=300;t+=10)assert(step(t,{ring}));
      assert(drive()>initial && z.catchup_gain[0]==16 && z.catchup_gain[1]==0);
      SentMotion outstanding;
      outstanding.record(now,{100,0});
      assert(outstanding.limit(z.budget(now,{}),{100,0})[0]==0);
      assert(step(310,{point(25,396)}) && z.pursuit[0]==0 && z.catchup_gain[0]<16);
      assert(step(320,{point(-12,396)}) && z.catchup_gain[0]==0);
      assert(z.near_factor<.7f); // same gap, legacy skull
      for(int t=330;t<=420;t+=10)assert(step(t,{ring}));
      assert(z.catchup_gain[0]>0);
      assert(!step(430,{}));
      assert(step(440,{ring}) && z.catchup_gain[0]==0);
      track.reset();
      for(int t=0;t<=300;t+=10)assert(step(t,{point(40,200)}));
      assert(z.catchup_gain[0]==0);
    }
    // A sustained moving miss can earn a bounded lead, but a stationary
    // offset or an already covered request must not create another send.
    {
      auto follow=[&](int gap,NearPolicy policy,float speed,bool automatic=false){
        track.reset();
        auto ring=point(40,gap);ring.badges->ring=true;
        for(int t=0;t<=200;t+=10){
          z={};z.policy=policy;
          (automatic?z.automatic:z.hand).visible[0]=speed*t;
          assert(track.update({ring},{},1,true,112,now+milliseconds(t),22,z));
          if(t<=150)assert(z.hold_px==SentMotion::XY{});
        }
        return z;
      };
      const auto base=follow(400,NearPolicy::balanced,1);
      const auto held=follow(400,NearPolicy::hold,1);
      assert(held.hold_px[0]==16 && held.hold_px[1]==0);
      assert(held.command[0]==base.command[0]+16);
      SentMotion sent;
      sent.record(now+milliseconds(198),{100,0});
      assert(sent.limit(held.budget(now+milliseconds(200),{{1.686329f,1.146398f},22,30}),{40,0})[0]==0);
      auto ring=point(15,400);ring.badges->ring=true;
      z={};z.policy=NearPolicy::hold;z.hand.visible[0]=210;
      assert(track.update({ring},{},1,true,112,now+milliseconds(210),22,z));
      assert(z.closing[0]==1 && z.hold_px[0]==0);
      for(int gap:{200,395})
        assert(follow(gap,NearPolicy::hold,1).hold_px[0]==0);
      assert(follow(400,NearPolicy::hold,0).hold_px[0]==0);
      assert(follow(400,NearPolicy::hold,-1).hold_px[0]==0);
      assert(follow(400,NearPolicy::hold,1,true).hold_px[0]==0 && z.stall[0]>.5f);
    }
    // Close rings accelerate a confirmed vertical offset, not the first
    // frame, a closing gap, or motion already covered by pending credit.
    {
      auto ring=point(0,400);
      ring.badges->ring=true;
      ring.y1=ring.y2=40;
      track.reset();
      assert(step(0,{ring}) && z.near_chase_y==0);
      assert(step(10,{ring}) && z.near_chase_y>.99f);
      auto request=[&](SyncFrame sample){
        AimmyPointerMotion c(AimmyPath::sync,.68f,true,1,4,2);
        return sample.drive(c,{{.267821f,.360911f},32,30},.01f,1)[1];
      };
      auto normal=z;normal.near_chase_y=0;
      assert(request(z)>request(normal));
      z.hand.pending[1]=40;
      assert(request(z)==0);
      z={};z.automatic.counts[1]=-10;
      assert(track.update({ring},{},1,true,112,now+milliseconds(15),32,z));
      assert(z.turn_cut[1]==0); // allow a turn before first contact
      ring.y1=ring.y2=20;
      z={};z.automatic.counts[1]=-10;
      assert(track.update({ring},{},1,true,112,now+milliseconds(20),32,z));
      assert(z.near_chase_y==0);
      z={};z.automatic.counts[1]=-10;
      assert(track.update({ring},{},1,true,112,now+milliseconds(30),32,z));
      assert(z.turn_cut[1]>.9f && z.turn_cut[0]==0);
      ring.badges->ring=false;
      assert(step(40,{ring}) && z.near_chase_y==0);
      ring.badges->ring=true;
      track.reset();
      for(int i=0;i<=10;++i){
        ring.y1=ring.y2=60;
        z={};z.automatic.visible[1]=i*5.f;
        assert(track.update({ring},{},1,true,112,now+milliseconds(10*i),32,z));
      }
      assert(z.stall[1]>.5f && z.near_chase_y==0);
    }
    // A frozen view must shed extra gain without cancelling position feedback.
    // A real manual countermove must not look like a stalled camera.
    for(bool counter:{false,true}){
      track.reset();
      for(int i=0;i<=40;++i){
        z={};z.automatic.visible[0]=i*5.f;
        if(counter)z.hand.visible[0]=-i*5.f;
        assert(track.update({point(60,460)},{},1,true,112,now+milliseconds(10*i),32,z));
        if(i>=10 && !counter)assert(z.stall[0]>.5f && z.catchup_gain[0]==0 && z.command[0]>0);
      }
      if(counter)assert(z.stall[0]==0 && z.catchup_gain[0]>0);
      for(int i=1;i<=20;++i){
        z={};z.automatic.visible[0]=200.f;
        if(counter)z.hand.visible[0]=-200.f;
        assert(track.update({point(60,460)},{},1,true,112,now+milliseconds(400+10*i),32,z));
      }
      assert(z.stall[0]==0 && z.catchup_gain[0]>0);
    }
    track.reset();
    auto turn=[&](int t,float x,int sent){
      z={};z.automatic.counts[0]=sent;
      assert(track.update({point(x)},{},1,true,112,now+milliseconds(t),32,z));
      return z.turn_cut[0];
    };
    assert(turn(0,10,0)==0 && turn(10,-10,8)==0);
    assert(turn(20,10,0)>0 && z.turn_cut[1]==0);
    assert(turn(30,10,8)==0);
    assert(!step(40,{}));
    assert(turn(50,-10,8)==0);
    // Same outward drift, with and without a recent centre contact.
    // A pause in the short window should not erase the longer trend.
    for(float offset:{0.f,30.f}){
      track.reset();
      for(int i=0;i<5;++i)
        assert(step(i*10,{point(offset+12.f*std::array{0,1,2,2,3}[i],460)}));
      assert(offset==0 ? z.hold_delta[0]>0 : z.hold_delta[0]==0);
      assert(!step(50,{}));
      assert(step(60,{point(offset+40,460)}) && z.hold_delta[0]==0 && z.lead[0]==0);
    }
    track.reset();
    for(int i=0;i<=3;++i)assert(step(i*10,{point(i*5.f,460)}));
    z={};z.hand.pending={-5,0};
    assert(track.update({point(20,460)},{},1,true,112,now+milliseconds(40),32,z));
    assert(z.hold_delta[0]==0 && z.command[0]>20);
    track.reset();
    for(int i=0;i<6;++i)assert(step(i*10,{point(std::array{20,3,18,5,10,15}[i],460)}));
    z={};z.hand.pending={-5,0};
    assert(track.update({point(20,460)},{},1,true,112,now+milliseconds(60),32,z));
    assert(z.hold_delta[0]<0 && z.command[0]==20);
    track.reset();
    for(int i=0;i<4;++i)assert(step(i*10,{point(0,460)}));
    assert(step(40,{point(35,460)}) && z.hold_delta[0]==0);
    MotionHints hints;
    using K=MotionKeys;
    constexpr unsigned old_space=4;
    assert(hints.sample(old_space,now).hint==SentMotion::XY{});
    const auto dash=hints.sample(K::dash|old_space,now+milliseconds(128));
    assert(dash.held==K::dash && dash.pressed==K::dash && dash.hint==SentMotion::XY({1,1}));
    assert(hints.sample(K::dash,now+milliseconds(192)).hint==SentMotion::XY({.5f,.5f}));
    const auto held_dash=hints.sample(K::dash|old_space,now+milliseconds(240));
    assert(!held_dash.pressed && held_dash.hint==SentMotion::XY{});
    const auto retired=hints.sample(3u,now+milliseconds(248));
    assert(!retired.held && !retired.pressed && retired.hint==SentMotion::XY{});
    // Real drift stays constant despite alternating key states and pointer-only grabs.
    SyncTrack reference,with_keys;
    hints={};
    int events=0;
    for(int i=0;i<1000;++i){
      const auto t=now+milliseconds(8*i);
      const unsigned held=(i%7==0?old_space:0)|(i%11==0?K::dash:0);
      SyncFrame plain,active;
      active.keys=hints.sample(held,t);
      events+=active.keys.pressed!=0;
      const auto d=point(i*4.f,445);
      assert(reference.update({d},{},1,true,112,t,50,plain));
      assert(with_keys.update({d},{},1,true,112,t,50,active));
      assert(active.state==(i?SyncFrame::continued:SyncFrame::acquired));
      assert(active.lead==plain.lead && active.command==plain.command && active.key_cut==SentMotion::XY{});
      SyncFrame repeat;repeat.fresh=false;
      assert(!with_keys.update({point(-999)},{},1,true,112,t+milliseconds(4),50,repeat));
      assert(repeat.state==SyncFrame::repeated);
    }
    std::cout<<"1000 fresh + 1000 repeats, key edge frames="<<events<<", lock interruptions=0, command differences=0\n";
    for(auto key:{old_space,K::dash}){
      SyncTrack clean,assisted;
      for(int i=0;i<12;++i){
        const auto t=now+milliseconds(8*i);
        float x=8.f*i-std::max(i-6,0)*6.f;
        Detection d{x,x,x,x,1,1,BadgeCenters{0,0,445,0}};
        SyncFrame a,b;b.keys=MotionHints{}.sample(key,t);
        assert(clean.update({d},{},1,true,112,t,50,a));
        assert(assisted.update({d},{},1,true,112,t,50,b));
        assert(a.velocity==b.velocity && a.state==b.state);
        for(int axis=0;axis<2;++axis){
          const bool affected=key==K::dash;
          if(i==7 && affected)assert(b.lead[axis]<a.lead[axis] && b.lead[axis]>=.699f*a.lead[axis]);
          if(!affected || i==11)assert(a.lead[axis]==b.lead[axis]);
        }
      }
    }
    std::cout<<"sync: foreground motion accounting, reversal, occlusion and ambiguity passed\n";
  }
  {
    using namespace mrzh;
    AimmyPointerMotion fine(AimmyPath::fine,.68f,true,1.f,4.f,2.f);
    // No impulses on alternating near-centre observations, including
    // when uneven frame times would have changed the integer rounding.
    for(int n=0;n<60;++n){
      const float y=n%2?2.f:-2.f;
      assert(fine.output(0,y,n%2?.012f:.003f,0,0,{},1)[1]==0);
    }
    // A persistent one-pixel offset must eventually move, even with Y
    // scaled down. A covered error may not request another step.
    int corrections=0;
    for(int n=0;n<24;++n)
      corrections+=int(fine.output(0,1,.008f,0,0,{},.74f)[1]);
    assert(corrections>0);
    assert(fine.output(0,4,.008f,0,0,{0,4},1)[1]==0);
    assert(fine.output(0,-160,.008f,0,0,{},1)[1]<0);
    fine.reset();
    assert(fine.output(0,8,0,0,0,{},1)[1]==0);
    std::cout<<"fine: sign noise, persistent sub-count motion, delay and fast turn passed\n";
  }
  {
    using namespace mrzh;
    AimmyPointerMotion old(AimmyPath::fine,.68f,true,1.f,4.f,2.f);
    AimmyPointerMotion fast(AimmyPath::close_range,.68f,true,1.f,4.f,2.f);
    AimmyPointerMotion strong(AimmyPath::rapid,.68f,true,1.f,4.f,2.f);
    // A tiny Y error on a distant target must not change either axis.
    for(float x:{180.f,90.f,56.f,-80.f}){
      const auto reference=old.output(x,8,.008f,0,0,{12,3},.74f);
      assert(reference==fast.output(x,8,.008f,0,0,{12,3},.74f));
      assert(reference==strong.output(x,8,.008f,0,0,{12,3},.74f));
    }
    SentMotion history;
    const auto now=SentMotion::Time{};
    history.record(now,{0,6});
    const auto pending=history.unseen(now);
    assert(history.limit({now,{0,8},false},{0,8})[1]==0);
    assert(history.limit({now,{0,8},true},{0,8})[1]==3);
    assert(history.limit({now,{80,8},true},{0,8})[1]==0);
    old.reset();fast.reset();strong.reset();
    const auto previous=old.output(0,8,.010f,0,0,pending,1);
    const auto close=fast.output(0,8,.010f,0,0,pending,1);
    assert(close[1]>previous[1]);
    const auto boosted=strong.output(0,8,.010f,0,0,pending,1);
    assert(boosted[1]>close[1]);
    history.record(now,{0,3});
    assert(history.limit({now,{0,8},true},{0,8})[1]==0);
    for(int n=0;n<32;++n){
      assert(fast.output(0,n%2?8.f:-8.f,.008f,0,0,{},1)[1]==0);
      assert(strong.output(0,n%2?8.f:-8.f,.008f,0,0,{},1)[1]==0);
    }
    std::cout<<"close range: far parity, bounded near correction and sign noise passed\n";
  }
  {
    mrzh::SentMotion pending;
    const auto t0=mrzh::SentMotion::Time{};
    pending.record(t0,{100,0});
    const auto near_value=pending.unseen(t0+std::chrono::milliseconds(10));
    const auto gone=pending.unseen(t0+std::chrono::milliseconds(70));
    assert(near_value[0]>0 && gone[0]==0);
    assert(mrzh::SentMotion::residual(100,40)==60);
    assert(mrzh::SentMotion::residual(20,40)==0);
    assert(mrzh::SentMotion::residual(-20,40)==-20);
    assert(pending.limit({t0,{-3,0}},{-1,0})[0]==0);
    assert(pending.limit({t0+std::chrono::milliseconds(60),{-3,0}},{-1,0})[0]==-1);
    std::cout<<"feedback compensation passed: pending credit decays and never reverses\n";
  }
  {
    using Motion=mrzh::SentMotion;
    std::promise<void> busy,release;
    auto gate=release.get_future();
    std::vector<mrzh::MouseOutputEvent> events;
    mrzh::MouseOutput out([]{return mrzh::WindowTarget{1,800,600};},
      [](auto){return true;},[&](int x,int){
        if(x==-80){busy.set_value();gate.wait();}
        return x==30?0U:1U;
      },[&](const auto& e){events.push_back(e);});
    out.configure(1,200);
    const auto ready=std::chrono::steady_clock::now();
    auto issue=[&](int x,int y,float error){
      out.move(x,y,0,nullptr,Motion::Budget{ready,{error,130}});
    };
    auto drain=[&]{
      for(int n=0;n<500&&out.snapshot().pending;++n)std::this_thread::sleep_for(std::chrono::milliseconds(2));
      assert(!out.snapshot().pending);
    };
    issue(-80,0,-100);
    assert(busy.get_future().wait_for(std::chrono::seconds(2))==std::future_status::ready);
    issue(-90,120,-90);
    release.set_value();drain();
    assert(events.size()==2 && events.back().sent[0]==-10 && events.back().sent[1]==100);
    out.reset(true);
    issue(-70,0,-80);drain();
    assert(events.back().status==mrzh::MouseEventStatus::limited);
    issue(30,0,30);drain();
    assert(events.back().status==mrzh::MouseEventStatus::rejected);
    issue(29,0,30);drain();
    assert(events.back().sent[0]==29);
    issue(-30,0,-100);drain();
    assert(events.back().sent[0]==-10);
    out.reset();
    issue(-50,0,-100);drain();
    assert(events.back().sent[0]==-50);
    std::cout<<"budget passed: in-flight, clipping, loss, rejection, reversal and reset\n";
  }
  {
    // Stall the first fake send while two newer frames arrive.
    std::promise<void> busy,release;
    auto gate=release.get_future();
    std::filesystem::path dir;
    {
      mrzh::Trace log("runs/trace/simulated");
      dir=log.directory();assert(!dir.empty());
      mrzh::MouseOutput out([]{return mrzh::WindowTarget{1,800,600};},
        [](auto){return true;},[&](int x,int){
          if(x==1){busy.set_value();gate.wait();}
          if(x==3){SetLastError(ERROR_ACCESS_DENIED);return 0U;}
          return 1U;
        },[&](const auto& e){log.record(e);});
      out.configure(1,20);
      for(int i=1;i<=3;++i){
        mrzh::FrameTrace row{};
        row.frame=i;row.aim=row.armed=true;row.detections=1;
        row.target=mrzh::Detection{492,492,508,508,.81F,1,mrzh::BadgeCenters{400,454,600,454,.91F,.81F,72,72}};
        row.width=row.height=1000;row.focus=392;row.stats={1,1,1,0};
        row.grab_start=row.ready=row.decision=std::chrono::steady_clock::now();
        row.control_x=static_cast<float>(i);row.control_y=-22;
        assert(out.move(row.control_x,row.control_y,row.frame,&row.sequence)==mrzh::MouseMoveResult::queued);
        assert(row.sequence==row.frame);
        log.record(row);
        if(i==1)assert(busy.get_future().wait_for(std::chrono::seconds(2))==std::future_status::ready);
      }
      release.set_value();
      for(int n=0;n<500 && out.snapshot().pending;++n)std::this_thread::sleep_for(std::chrono::milliseconds(2));
      auto state=out.snapshot();
      assert(!state.pending && state.dropped_count==1 && state.sent_count==1 && state.failed_count==1);
    }
    std::ifstream moves(dir/"moves.csv");
    std::string line;
    std::getline(moves,line);
    assert(std::getline(moves,line) && line.starts_with("2,2,") && line.ends_with(",2,-20,0,0,replaced,0,0"));
    assert(std::getline(moves,line) && line.starts_with("1,1,") && line.ends_with(",1,-20,1,-20,sent,1,0"));
    assert(std::getline(moves,line) && line.starts_with("3,3,") && line.ends_with(",3,-20,0,0,failed,0,5"));
    assert(!std::getline(moves,line));
    std::cout<<"Trace passed: replacement, send and failure retain frame IDs: "<<dir<<'\n';
  }
  for(float fps:{30.F,60.F}){
    mrzh::AimmyPointerMotion split(mrzh::AimmyPath::axis_exponential,0.8F,true,0.5F,9.9F,2.F);
    mrzh::AimmyPointerMotion legacy(mrzh::AimmyPath::exponential,0.8F,true,0.5F,9.9F,2.F);
    mrzh::RelativeMotionAccumulator old_out,new_out;
    int old_noise=0,new_noise=0,travel=0;
    for(int i=0;i<60;++i){
      const float y=i%2?2.F:-2.F;
      const auto raw=legacy.step(160,y,160,y,1.F/fps);
      const auto next=split.step(160,y,160,y,1.F/fps);
      const auto a=old_out.step(raw[0],raw[1]*0.74F,1,200);
      const auto b=new_out.step(next[0],next[1]*0.74F,1,200);
      assert(a[0]==b[0]&&a[0]>0&&b[1]==0);
      travel+=b[0];old_noise+=std::abs(a[1]);new_noise+=std::abs(b[1]);
    }
    assert(old_noise==840&&new_noise==0);
    split.reset();int small_steps=0;
    for(int i=0;i<20;++i)small_steps+=split.step(2,0,2,0,1.F/fps)[0];
    assert(small_steps>0);
    split.configure(mrzh::AimmyPath::exponential,0.8F,true,0.5F,9.9F,2.F);
    assert(split.step(2,0,2,0,1.F/fps)[0]==2);
    split.configure(mrzh::AimmyPath::axis_exponential,0.8F,true,0.5F,9.9F,2.F);
    assert(split.step(2,0,2,0,1.F/fps)[0]==0);
    std::cout<<"split fps="<<fps<<" abs_y="<<old_noise<<" -> "<<new_noise<<" same_x="<<travel<<" sustained_2px="<<small_steps<<'\n';
  }
  {
    static std::array<bool,256> keys{};
    auto read=[](int vk){return keys.at(vk);};
    mrzh::Hotkey key(VK_XBUTTON1,read);
    keys[VK_XBUTTON1]=true;
    assert(!key.refresh().presses&&!key.enabled()); // already held at launch
    keys[VK_XBUTTON1]=false;
    keys[VK_LBUTTON]=true;
    for(int i=0;i<1000;++i)assert(!key.refresh().presses&&!key.enabled());
    keys[VK_XBUTTON1]=true;
    key.sample();
    const auto activated=key.refresh();
    assert(activated.presses==1&&activated.activated&&key.enabled());
    for(int i=0;i<1000;++i){
      const auto held=key.refresh();
      assert(!held.presses&&!held.activated&&key.enabled());
    }
    keys[VK_XBUTTON1]=false;
    assert(!key.refresh().presses&&key.enabled());
    auto tap=[&]{keys[key.key()]=true;key.sample();keys[key.key()]=false;key.sample();};
    tap();const auto off=key.refresh();
    assert(off.presses==1&&!off.activated&&!key.enabled());
    tap();tap();const auto twice=key.refresh();
    assert(twice.presses==2&&!twice.activated&&!key.enabled());
    tap(); // discard pending activity when rebinding
    key.begin_capture();
    assert(!key.poll_capture()&&key.capturing());
    keys[VK_LBUTTON]=false;
    assert(!key.poll_capture());
    keys[VK_XBUTTON2]=true;
    assert(key.poll_capture()==VK_XBUTTON2&&!key.capturing());
    assert(!key.refresh().presses&&!key.enabled());
    keys[VK_XBUTTON2]=false;key.sample();
    keys[VK_XBUTTON2]=true;assert(key.refresh().presses==1&&key.enabled());
    keys[VK_XBUTTON2]=false;
    for(int reserved:{VK_ESCAPE,VK_F12}){
      key.begin_capture();key.poll_capture();keys[reserved]=true;
      assert(!key.poll_capture()&&!key.capturing()&&key.key()==VK_XBUTTON2);
      keys[reserved]=false;
      assert(key.refresh().stop==(reserved==VK_F12)&&!key.enabled());
    }
    key.sample();tap();assert(key.refresh().presses==1&&key.enabled());
    keys[VK_XBUTTON2]=true;key.sample();
    keys[VK_F12]=true;key.sample();keys[VK_F12]=false;
    const auto stopped=key.refresh();
    assert(stopped.stop&&!stopped.presses&&!stopped.activated&&!key.enabled());
    assert(!key.refresh().stop&&!key.enabled());
    keys[VK_XBUTTON2]=false;key.sample();tap();assert(key.refresh().presses==1&&key.enabled());
    std::cout<<"Input passed: pre-held, 1000 left-only, 1000 held, tap, double tap, rebind, Esc, F12 latch\n";
  }
  // Replay a Role detection from the 480px crop of reviewed frame v02_f001892.
  {
    const mrzh::Detection role{64.89F,90.61F,194.30F,418.78F,0.80561F,1};
    static bool pressed=false;
    mrzh::Hotkey side(VK_XBUTTON1,[](int vk){return vk==VK_XBUTTON1&&pressed;});
    mrzh::TargetLock selection;
    mrzh::AimmyPointerMotion path(mrzh::AimmyPath::exponential,0.8F,true,0.5F,9.9F,2.0F);
    std::atomic_bool in_game{true};
    mrzh::MouseOutput simulated([]{return mrzh::WindowTarget{1,2560,1440};},
      [&](std::uintptr_t){return in_game.load();},[](int dx,int dy){assert(dx<0&&dy>0);return 1U;});
    simulated.configure(1,200);
    auto tick=[&](bool held,const std::vector<mrzh::Detection>& boxes){
      pressed=held;
      if(side.refresh().presses){selection.reset();path.reset();simulated.reset();}
      auto target=selection.select(boxes,240,240,1,true,200);
      if(!side.enabled()||!target){simulated.reset();return;}
      const float x=target->center_x()-240,y=target->center_y()-240;
      const auto move=path.step(x,y,x,y,1.0F/60,0,0);
      assert(simulated.move(static_cast<float>(move[0]),move[1]*0.74F)==mrzh::MouseMoveResult::queued);
      for(int n=0;n<250&&simulated.snapshot().pending;++n)std::this_thread::sleep_for(std::chrono::milliseconds(2));
    };
    tick(false,{role});tick(true,{});
    assert(simulated.snapshot().queued_count==0);
    tick(true,{role});
    assert(simulated.snapshot().sent_count==1);
    tick(false,{role});
    assert(simulated.snapshot().sent_count==2);
    in_game=false;tick(false,{role});
    assert(simulated.snapshot().sent_count==2&&simulated.snapshot().last_error==ERROR_NOT_READY);
    in_game=true;tick(true,{role});tick(false,{role});
    assert(!side.enabled()&&simulated.snapshot().queued_count==3);
    std::cout<<"Role replay passed: toggle, no target, release stays on, foreground guard, second press off\n";
  }
  const mrzh::Detection a{0,0,10,10,0.9F,0}, b{1,1,11,11,0.8F,0}, body{0,0,10,10,0.95F,1};
  assert(mrzh::nms({a,b,body},0.4F).size()==2);
  auto selected=mrzh::select_target({body,a},5,5,0); assert(selected&&selected->class_id==0);
  mrzh::AimmyPointerMotion controller(mrzh::AimmyPath::cubic_bezier,0.8F,false,0.5F);auto motion_first=controller.step(100,50,100,50,0.016F);auto motion_second=controller.step(100,50,100,50,0.016F);assert(motion_first[0]>=0&&motion_first[1]>=0&&motion_second[0]>=0&&motion_second[1]>=0);controller.reset();auto reversed=controller.step(-100,0,-100,0,0.016F);assert(reversed[0]<=0);
  mrzh::AimmyPointerMotion exponential(mrzh::AimmyPath::exponential,0.8F,false,0.5F,8.0F,2.0F);auto near_step=exponential.step(10,0,10,0,0.016F);exponential.reset();auto edge_step=exponential.step(160,0,160,0,0.016F);assert(near_step[0]>=2&&edge_step[0]>=60&&edge_step[0]>near_step[0]);mrzh::AimmyPointerMotion extreme(mrzh::AimmyPath::exponential,0.8F,false,0.5F,100.0F,2.0F);auto extreme_edge=extreme.step(160,0,160,0,0.016F);assert(extreme_edge[0]>=500&&extreme_edge[0]<=600);
  mrzh::TargetLock lock;const mrzh::Detection first{190,190,210,210,0.9F,0},other{490,190,510,210,0.9F,0};auto locked=lock.select({first,other},320,200,0,true,120);assert(locked&&locked->center_x()==200);const mrzh::Detection moved{220,190,240,210,0.9F,0},center_decoy{300,190,320,210,0.8F,0};locked=lock.select({moved,center_decoy},320,200,0,true,120);assert(locked&&locked->center_x()==230);
  mrzh::KalmanTracker tracker(18,12); tracker.update(100,100,0.016F); auto point=tracker.update(102,101,0.016F); assert(std::isfinite(point[0])&&std::isfinite(point[1]));
  {
    static std::atomic_int samples{0};
    static bool confirm=false;
    mrzh::Hotkey probe_key(VK_F8,[](int vk){return vk==VK_F8 && confirm;});
    (void)probe_key.refresh(false);confirm=true;
    const auto confirmation=probe_key.refresh(false);
    assert(confirmation.presses==1 && !confirmation.activated && !probe_key.enabled());
    assert(!probe_key.refresh().presses && !probe_key.enabled());
    mrzh::Hotkey keyboard(VK_F8,[](int vk){return vk==VK_F8&&samples.fetch_add(1)==1;});
    keyboard.start_sampling();
    for(int n=0;n<500&&samples.load()<3;++n)std::this_thread::sleep_for(std::chrono::milliseconds(2));
    assert(samples.load()>=3&&keyboard.refresh().presses==1&&keyboard.enabled());
  }
  mrzh::RelativeMotionAccumulator motion;auto limited=motion.step(100,-100,1,12);assert(limited[0]==12&&limited[1]==-12);motion.reset();auto maximum=motion.step(700,-700,1,600);assert(maximum[0]==600&&maximum[1]==-600);motion.reset();auto fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==0&&fractional[1]==0);fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==0&&fractional[1]==0);fractional=motion.step(1,1,0.4F,12);assert(fractional[0]==1&&fractional[1]==1);
  std::mutex sent_mutex;std::vector<std::array<int,2>> sent;
  {std::atomic_bool foreground{true};mrzh::MouseOutput output([]{return mrzh::WindowTarget{1,800,600};},[&](std::uintptr_t handle){return foreground.load()&&handle==1;},[&](int x,int y){std::scoped_lock lock(sent_mutex);sent.push_back({x,y});return 1U;});output.configure(1,20);assert(output.move(12,-7)==mrzh::MouseMoveResult::queued);for(int i=0;i<100&&output.snapshot().sent_count==0;++i)std::this_thread::sleep_for(std::chrono::milliseconds(2));auto state=output.snapshot();assert(state.sent_count==1&&state.failed_count==0&&state.target_window==1&&state.last_send_count==1&&state.last_sent[0]==12&&state.last_sent[1]==-7);foreground=false;assert(output.move(5,2)==mrzh::MouseMoveResult::queued);for(int i=0;i<100&&output.snapshot().failed_count==0;++i)std::this_thread::sleep_for(std::chrono::milliseconds(2));state=output.snapshot();assert(state.failed_count==1&&state.last_error==ERROR_NOT_READY&&state.last_sent[0]==0&&state.last_sent[1]==0);}
  {std::scoped_lock lock(sent_mutex);assert(sent.size()==1&&sent[0][0]==12&&sent[0][1]==-7);}
  {mrzh::MouseOutput background([]{return mrzh::WindowTarget{2,800,600};},[](std::uintptr_t){return false;},[](int,int){assert(false);return 0U;});background.configure(1,20);assert(background.move(4,3)==mrzh::MouseMoveResult::queued);for(int i=0;i<100&&background.snapshot().failed_count==0;++i)std::this_thread::sleep_for(std::chrono::milliseconds(2));const auto state=background.snapshot();assert(state.failed_count==1&&state.sent_count==0&&state.last_error==ERROR_NOT_READY&&state.target_window==2);}
  {mrzh::MouseOutput missing([]{return mrzh::WindowTarget{};},[](std::uintptr_t){assert(false);return false;},[](int,int){assert(false);return 0U;});missing.configure(1,20);assert(missing.move(4,3)==mrzh::MouseMoveResult::queued);for(int i=0;i<100&&missing.snapshot().failed_count==0;++i)std::this_thread::sleep_for(std::chrono::milliseconds(2));const auto state=missing.snapshot();assert(state.failed_count==1&&state.sent_count==0&&state.last_error==ERROR_NOT_FOUND);}
  {mrzh::MouseOutput denied([]{return mrzh::WindowTarget{3,800,600};},[](std::uintptr_t){return true;},[](int,int){SetLastError(ERROR_ACCESS_DENIED);return 0U;});denied.configure(1,20);assert(denied.move(4,3)==mrzh::MouseMoveResult::queued);for(int i=0;i<100&&denied.snapshot().failed_count==0;++i)std::this_thread::sleep_for(std::chrono::milliseconds(2));const auto state=denied.snapshot();assert(state.failed_count==1&&state.sent_count==0&&state.last_error==ERROR_ACCESS_DENIED);}
  const std::filesystem::path config_path="mrzh_test_config.ini";{std::ofstream seed(config_path);seed<<"[model]\nconfidence = 0.45\n";}mrzh::Config config(config_path.string());config.set("model","confidence","0.61");config.set("control","kp_x","0.33");config.set("hotkey","key","119");config.save(config_path.string());mrzh::Config loaded(config_path.string());assert(std::abs(loaded.get_float("model","confidence",0)-0.61F)<0.001F);assert(std::abs(loaded.get_float("control","kp_x",0)-0.33F)<0.001F);assert(loaded.get_int("hotkey","key",0)==119);std::filesystem::remove(config_path);
  std::cout<<"mrzh_core_tests passed; Aimmy pointer-motion checks passed\n";
}
