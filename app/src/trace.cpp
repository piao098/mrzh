#include "trace.hpp"
#include <cstdio>
#include <iomanip>
#include <iostream>

namespace mrzh {
using namespace std::chrono;
double Trace::ms(Tick t) const {return duration<double,std::milli>(t-origin_).count();}
std::string Trace::local(Tick t) const {
  const auto value=wall_+duration_cast<system_clock::duration>(t-origin_);
  const auto seconds_part=floor<seconds>(value);
  const auto date=system_clock::to_time_t(seconds_part);
  std::tm tm{};
  localtime_s(&tm,&date);
  char text[40]{};
  std::snprintf(text,sizeof(text),"%04d-%02d-%02d %02d:%02d:%02d.%06d",
    tm.tm_year+1900,tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min,tm.tm_sec,
    static_cast<int>(duration_cast<microseconds>(value-seconds_part).count()));
  return text;
}

Trace::Trace(const std::filesystem::path& root){
  auto name=local(origin_);
  for(auto& c:name)if(c==':' || c==' ')c='-';
  auto dir=root/(name+"_"+std::to_string(GetCurrentProcessId()));
  std::error_code ec;
  if(!std::filesystem::create_directories(dir,ec))return;
  frames_.open(dir/"frames.csv");
  moves_.open(dir/"moves.csv");
  if(!frames_ || !moves_)return;
  frames_<<"frame,sequence,local_time,decision_ms,ready_ms,grab_ms,present_age_ms,acquire_ms,copy_submit_ms,map_wait_ms,row_copy_ms,accumulated,capture_skipped,timeouts,dt_ms,infer_ms,red_ms,blue_ms,"
           "left,top,width,height,focus,red_candidates,blue_searches,blue_matches,outside_focus,detections,"
           "class_id,score,x,y,error_x,error_y,red_x,red_y,red_score,red_d,blue_x,blue_y,blue_score,blue_d,"
           "aim,armed,control_x,control_y,reason,threshold1,threshold2,path,sensitivity,ema,smoothing,boost,"
           "floor,y_scale,cap,jitter,lock_radius,single_lock,preferred_class,unseen_x,unseen_y,residual_x,residual_y,focus_height,lock_state,lock_ms,hand_x,hand_y,auto_x,auto_y,hand_pending_x,hand_pending_y,auto_pending_x,auto_pending_y,camera_x,camera_y,velocity_x,velocity_y,lead_x,lead_y,command_x,command_y,desktop_seq,fresh,held,pressed,hint_x,hint_y,confidence_x,confidence_y,key_cut_x,key_cut_y,near_factor,crop_repeat,brake_x,brake_y,probe,closing_x,closing_y,"
           "far_factor,restraint_x,restraint_y,pursuit_x,pursuit_y,pointer_only_skipped,consumer_wait_ms,auto_delay_ms,hold_delta_x,hold_delta_y,ring,catchup_gain_x,catchup_gain_y,stall_x,stall_y,turn_cut_x,turn_cut_y,near_chase_y,"
           "arc_side,arc_rays,arc_ms,approach_x,approach_y,pump_ms,settings_ms,prior_calibration_ms,prior_visual_ms,hold_px_x,hold_px_y\n"<<std::fixed<<std::setprecision(4);
  moves_<<"frame,sequence,local_time,requested_ms,send_ms,completed_ms,elapsed_ms,requested_x,requested_y,"
          "sent_x,sent_y,status,send_count,error\n"<<std::fixed<<std::setprecision(4);
  pending_.reserve(capacity);
  batch_.reserve(capacity);
  directory_=dir;
  writer_=std::thread([this]{run();});
}

Trace::~Trace(){
  if(!writer_.joinable())return;
  {std::lock_guard lock(mutex_);stopping_=true;}
  ready_.notify_one();
  writer_.join();
  std::ofstream audit(directory_/"summary.txt");
  audit<<"lost_records="<<lost_<<"\nwrite_error="<<(!frames_ || !moves_)<<'\n';
  if(lost_ || !frames_ || !moves_ || !audit)
    std::ofstream("runs/mrzh.log",std::ios::app)<<local(steady_clock::now())<<" | incomplete trace "<<directory_<<" lost="<<lost_<<'\n';
}

void Trace::record(const Record& record) noexcept {
  if(directory_.empty())return;
  std::lock_guard lock(mutex_);
  if(pending_.size()==capacity){++lost_;return;}
  pending_.push_back(record);
  if(pending_.size()==128)ready_.notify_one();
}

void Trace::run(){
  for(;;){
    {
      std::unique_lock lock(mutex_);
      ready_.wait_for(lock,milliseconds(250),[this]{return stopping_ || pending_.size()>=128;});
      if(stopping_ && pending_.empty())break;
      pending_.swap(batch_);
    }
    for(const auto& item:batch_)std::visit([this](const auto& r){write(r);},item);
    batch_.clear();
    frames_.flush();moves_.flush();
  }
  frames_.close();moves_.close();
}

void Trace::write(const FrameTrace& f){
  const auto& s=f.settings;
  frames_<<f.frame<<','<<f.sequence<<','<<local(f.decision)<<','<<ms(f.decision)<<','<<ms(f.ready)<<','
         <<ms(f.ready)-ms(f.grab_start)<<','<<f.present_age_ms<<','<<f.acquire_ms<<','<<f.copy_submit_ms<<','
         <<f.map_wait_ms<<','<<f.row_copy_ms<<','<<f.accumulated<<','<<f.capture_skipped<<','<<f.timeouts<<','
         <<f.dt_ms<<','<<f.inference_ms<<','<<f.stats.red_ms<<','<<f.stats.blue_ms<<','<<f.left<<','<<f.top<<','<<f.width<<','<<f.height<<','<<f.focus<<','
         <<f.stats.red_candidates<<','<<f.stats.blue_searches<<','<<f.stats.blue_matches<<','<<f.stats.outside_focus
         <<','<<f.detections<<',';
  if(f.target){
    const auto& t=*f.target;
    frames_<<t.class_id<<','<<t.confidence<<','<<t.center_x()<<','<<t.center_y()<<','
           <<t.center_x()-f.width*.5f<<','<<t.center_y()-f.height*.5f<<',';
  }else frames_<<",,,,,,";
  if(f.target && f.target->badges){
    const auto& b=*f.target->badges;
    frames_<<b.red_x<<','<<b.red_y<<','<<b.red_score<<','<<b.red_diameter<<','
           <<b.blue_x<<','<<b.blue_y<<','<<b.blue_score<<','<<b.blue_diameter<<',';
  }else frames_<<",,,,,,,,";
  const auto reason=f.probe?"calibration":!f.sync.fresh?"repeat":!f.aim?"off":!f.armed?"disarmed":!f.detections?"no_detection":
                    !f.target?"no_lock":!f.sequence?"zero_step":"queued";
  frames_<<f.aim<<','<<f.armed<<','<<f.control_x<<','<<f.control_y<<','<<reason<<','
         <<s.confidence<<','<<s.iou<<','<<s.movement_path<<','<<s.aimmy_sensitivity<<','<<s.ema_enabled<<','
         <<s.ema_smoothing<<','<<s.exponential_edge_boost<<','<<s.exponential_min_speed<<','<<s.y_rate_multiplier
         <<','<<s.max_speed<<','<<s.mouse_jitter<<','<<s.lock_radius<<','<<s.single_target_lock<<','<<s.preferred_class
         <<','<<f.unseen[0]<<','<<f.unseen[1]<<',';
  if(f.settings.movement_path==static_cast<int>(AimmyPath::sync) && f.target && f.sync.state!=SyncFrame::idle)
    frames_<<SentMotion::residual(f.sync.command[0],f.unseen[0])<<','<<SentMotion::residual(f.sync.command[1],f.unseen[1]);
  else if(f.target)frames_<<SentMotion::residual(f.target->center_x()-f.width*.5f,f.unseen[0])<<','
                     <<SentMotion::residual(f.target->center_y()-f.height*.5f,f.unseen[1]);
  else frames_<<',';
  const auto& z=f.sync;
  frames_<<','<<f.focus_height<<','<<z.state<<','<<z.age_ms;
  const auto pair=[this](const auto& xy){frames_<<','<<xy[0]<<','<<xy[1];};
  pair(z.hand.counts);pair(z.automatic.counts);pair(z.hand.pending);pair(z.automatic.pending);
  pair(z.camera);pair(z.velocity);pair(z.lead);pair(z.command);
  frames_<<','<<f.desktop_sequence<<','<<z.fresh<<','<<z.keys.held<<','<<z.keys.pressed;
  pair(z.keys.hint);pair(z.confidence);pair(z.key_cut);frames_<<','<<z.near_factor<<','<<f.crop_repeat;pair(z.brake);frames_<<','<<f.probe;pair(z.closing);
  frames_<<','<<z.far_factor;pair(z.restraint);pair(z.pursuit);
  frames_<<','<<f.pointer_only_skipped<<','<<f.consumer_wait_ms<<','<<f.auto_delay_ms;
  pair(z.hold_delta);frames_<<','<<(f.target && f.target->badges && f.target->badges->ring);
  pair(z.catchup_gain);pair(z.stall);pair(z.turn_cut);frames_<<','<<z.near_chase_y
    <<','<<f.stats.arc_side<<','<<f.stats.arc_rays<<','<<f.stats.arc_ms;
  pair(z.approach);
  frames_<<','<<f.pump_ms<<','<<f.settings_ms<<','<<f.prior_calibration_ms<<','<<f.prior_visual_ms;
  pair(z.hold_px);frames_<<'\n';
}

void Trace::write(const MouseOutputEvent& e){
  const bool called=e.send_at!=Tick{};
  const char* status="unknown";
  switch(e.status){
    case MouseEventStatus::sent:status="sent";break;
    case MouseEventStatus::rejected:status=called?"failed":e.error==ERROR_NOT_READY?"background":"no_window";break;
    case MouseEventStatus::replaced:status="replaced";break;
    case MouseEventStatus::reset_dropped:status="reset";break;
    case MouseEventStatus::shutdown_dropped:status="shutdown";break;
    case MouseEventStatus::limited:status="limited";break;
  }
  moves_<<e.frame_id<<','<<e.sequence<<','<<local(called?e.send_at:e.completed_at)<<','<<ms(e.requested_at)<<',';
  if(called)moves_<<ms(e.send_at);
  moves_<<','<<ms(e.completed_at)<<','<<ms(e.completed_at)-ms(e.requested_at)<<','
        <<e.requested[0]<<','<<e.requested[1]<<','<<e.sent[0]<<','<<e.sent[1]<<','<<status<<','
        <<e.send_count<<','<<e.error<<'\n';
}
}
