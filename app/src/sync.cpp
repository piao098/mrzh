#include "sync.hpp"
#include <algorithm>
#include <cmath>

namespace mrzh {
namespace {
float ms(SyncTrack::Time a,SyncTrack::Time b){return std::chrono::duration<float,std::milli>(a-b).count();}
float gap(const Detection& d){return d.badges?float(d.badges->blue_x-d.badges->red_x):0.f;}
// Normalize only the close-range control scale, never screen geometry.
float near_gap(const Detection& d){return d.badges && d.badges->ring?gap(d)/.9f:gap(d);}
float ramp(float x){return std::clamp(x,0.f,1.f);}

// A point that just left the centre can be moving steadily even if the
// short velocity estimate flickers. Use the longer trend only as a floor
// for an outward lead, never as a second command or an association hint.
float retention_lead(const SyncFrame& row,int a,float error,float span,float trend,
                     float straight,float step,float delay,float contact){
  const float direction=std::copysign(1.f,error);
  const float weight=(1.f-row.far_factor)*contact;
  float lead=row.lead[a];
  if(error!=0 && span>=24.f && row.velocity[a]*direction>=0 && step*direction>0){
    // Exclude the newest step from the evidence for earlier movement:
    // one displaced detection alone cannot authorize extrapolation.
    const float support=ramp(((trend-step)*direction-4.f)/12.f)*ramp(step*direction/2.f);
    const float strength=ramp((std::abs(trend)-24.f)/12.f)*support;
    const float projected=std::clamp(trend/span*std::min(delay,32.f),-30.f,30.f)*
        straight*(1.f-row.brake[a])*(1.f-row.key_cut[a])*strength;
    if(projected*direction>std::abs(lead))
      lead=std::lerp(lead,projected,weight*(1.f-row.closing[a]));
  }
  // A consistent crossing can be genuine motion. Only retract the lead
  // on a winding path with opposite camera motion still in flight.
  const float incoming=row.pending()[a]*direction;
  if(lead*error>0 && incoming<0)
    lead*=1.f-weight*ramp(-incoming/4.f)*ramp((48.f-std::abs(error))/24.f)*
          ramp((.65f-straight)/.30f);
  return lead;
}
}
MotionKeys MotionHints::sample(unsigned held,SentMotion::Time now){
  held&=MotionKeys::dash; // ignore retired bits in old traces
  MotionKeys k{held,held & ~previous_};
  if(k.pressed)dash_pressed_=now;
  previous_=held;
  if(dash_pressed_)
    k.hint.fill(std::clamp((96.f-ms(now,*dash_pressed_))/64.f,0.f,1.f));
  return k;
}
SentMotion::Response SyncFrame::output_response(SentMotion::Response measured){
  // Calibration describes motion, not permission to send more. Keep at
  // least the original cost per count and the later of both decay edges.
  SentMotion::Response guard;
  for(int a=0;a<2;++a)guard.scale[a]=std::max(guard.scale[a],measured.scale[a]);
  const float start=std::max(SentMotion::full_effect_ms,measured.delay_ms-.5f*measured.spread_ms);
  const float end=std::max(SentMotion::full_effect_ms+SentMotion::fade_effect_ms,
                           measured.delay_ms+.5f*measured.spread_ms);
  guard.delay_ms=.5f*(start+end);
  guard.spread_ms=end-start;
  return guard;
}
void SyncFrame::observe_closing(XY previous,XY error,float delay){
  closing={};
  if(state!=continued || age_ms<=0)return;
  for(int a=0;a<2;++a){
    // Use screen error, including both sources of camera movement. A step
    // across zero is already moving away on the new side.
    const float approach=std::copysign(1.f,error[a])*(previous[a]-error[a]);
    const float travel=std::max(0.f,approach-1.f)*std::min(delay,50.f)/std::max(age_ms,6.f);
    closing[a]=std::clamp(travel/std::max(6.f,std::abs(error[a])),0.f,1.f);
  }
}
SyncFrame::XY SyncFrame::drive(AimmyPointerMotion& controller,SentMotion::Response response,float dt,float y_scale) const{
  const auto credit=pending();
  const auto cost=output_response(response).scale;
  XY correction=command,remaining=credit,feed{};
  for(int a=0;a<2;++a){
    if(lead[a]*command[a]<=0 || age_ms<=0)continue;
    // Reserve the part of the outstanding motion required for steady travel.
    // The existing close/far controller corrects only the remaining offset.
    const float interval=std::min(age_ms,12.f);
    const float travel=std::abs(velocity[a])*interval;
    const float distance=std::min(std::abs(lead[a]),std::abs(command[a]));
    const float already=std::clamp(std::copysign(1.f,command[a])*credit[a],0.f,distance);
    const float follow=std::min(distance-already,travel);
    const float rate=std::lerp(response.scale[a],cost[a],std::max(closing[a],restraint[a]));
    // Limit both counts/ms and px/ms. The velocity feed is already in counts.
    feed[a]=std::copysign(std::min(follow/rate,2.f*interval/std::max(1.f,response.scale[a])),command[a]);
    correction[a]-=std::copysign(already+follow,command[a]);
    remaining[a]-=std::copysign(already,command[a]);
  }
  auto out=controller.output(correction[0],correction[1],dt,0,0,remaining,y_scale);
  for(int a=0;a<2;++a){
    // Only the legacy base curve is in uncalibrated counts. Pursuit,
    // vertical chase and approach below already divide by the axis scale.
    out[a]=out[a]*std::min(1.f,1.2f/response.scale[a])+feed[a];
    if(pursuit[a]>0){
      // Replace, never add to, a weak request. Account for outstanding
      // motion even when the ordinary turn ramp has suppressed this axis.
      const float residual=SentMotion::residual(command[a],credit[a]);
      const float catchup=residual*std::min(dt*(16.f+catchup_gain[a]),.4f)/response.scale[a]*(a?y_scale:1.f);
      if(std::abs(catchup)>std::abs(out[a]))out[a]=std::lerp(out[a],catchup,pursuit[a]);
    }
  }
  // Fast vertical response replaces a weaker request. The sender still
  // applies the original shared budget, including all outstanding motion.
  if(near_chase_y>0.f){
    const float residual=SentMotion::residual(command[1],credit[1]);
    const float chase=residual*std::min(dt*95.f,.65f)/response.scale[1]*y_scale;
    if(std::abs(chase)>std::abs(out[1]))out[1]=std::lerp(out[1],chase,near_chase_y);
  }
  // Ease repeated corrections on small targets, keeping the first move
  // after acquisition or a gap intact. Scale before fractional accumulation.
  if(state==continued && far_factor>0.f){
    out[0]*=1.f-.25f*far_factor;
    out[1]*=1.f-.075f*far_factor;
  }
  if(state==continued && range_gain>1.f){
    for(auto& axis:out)axis*=range_gain;
  }
  for(int a=0;a<2;++a){
    if(approach[a]>0){
      const bool tight=policy==NearPolicy::tight;
      const float rate=a?(tight?143.f:125.f):(tight?92.f:65.f)+.5f*catchup_gain[0];
      const float delta=SentMotion::residual(command[a],credit[a]);
      // The balanced curve was fit at 32 ms. Reach its existing ceiling
      // sooner at 22 ms, only on axes that do not require the cost floor.
      const float pace=!tight && cost[a]==response.scale[a] ?
          1.f+ramp((32.f-response.delay_ms)/10.f) : 1.f;
      const float request=delta*std::min(dt*rate*pace,tight?.85f:.8f)/response.scale[a]*(a?y_scale:1.f);
      // Replace the old request, including its velocity feed, before limiting.
      out[a]=std::lerp(out[a],request,approach[a]);
    }
    out[a]*=1.f-turn_cut[a];
  }
  return out;
}
float SyncTrack::near_lead(const SyncFrame& row,int a,Time ready,float error,float world) const{
  // Fit to the motion that remains after removing our own camera travel.
  // The short window reacts to turns; the two longer windows correct drift.
  // Use elapsed time rather than extrapolating an incomplete history.
  struct Window { float duration,relative,manual; };
  static constexpr Window balanced[]={{12,1.6f,-.1f},{28,-.8f,0},{56,.3f,.9f}};
  static constexpr Window tight[]={{8,1.19f,-1.49f},{31,-.06f,.38f},{42,.09f,1.22f}};
  const bool fast=row.policy==NearPolicy::tight;
  float relative=0,manual=0;
  int j=count_-1;
  const auto& windows=fast?tight:balanced;
  for(const auto& window:windows){
    while(j>0 && ms(ready,samples_[j].t)<window.duration)--j;
    const auto& old=samples_[j];
    const float factor=window.duration/std::max(window.duration,ms(ready,old.t));
    const float travel=(error-old.error[a]+row.automatic.visible[a]-old.automatic[a])*factor;
    relative+=travel*window.relative;
    manual+=((world-old.world[a])*factor-travel)*window.manual;
  }
  const float hand=row.hand.pending[a],along=std::copysign(1.f,error);
  const float prediction=relative*(fast&&a?1.6f:1.f)+manual-(fast?1.76f:2.f)*hand
                        -(fast?.74f:0.f)*std::min(0.f,hand*along)*along;
  const float limit=fast?63.f:35.f;
  const float remaining=std::max(0.f,std::abs(error)+std::clamp(prediction,-limit,limit)*along);
  return (remaining-std::abs(error))*along;
}
float SyncTrack::timing_weight() const{
  if(!last_ || missing_)return 0.f;
  const float moving=ramp((std::hypot(velocity_[0],velocity_[1])-.2f)/.45f);
  return moving*ramp((near_gap(*last_)-240.f)/200.f);
}
SyncTrack::Time SyncTrack::observation(Time ready,float shift_ms) const{
  const auto adjusted=ready-std::chrono::microseconds(std::llround(shift_ms*1000));
  // A missing timestamp adjacent to a valid one must not reverse time.
  return last_ && adjusted<=last_time_ ? std::max(ready,last_time_+std::chrono::milliseconds(1)) : adjusted;
}
std::optional<Detection> SyncTrack::update(const std::vector<Detection>& points,XY center,
    int preferred,bool lock,float radius,Time ready,float delay,SyncFrame& row){
  const bool remember=row.tracking_active && row.keys.hint[0]==0;
  if(!remember){lag_ms_={};history_={};}
  if(!row.fresh){row.state=SyncFrame::repeated;return {};}
  XY camera{};
  for(int a=0;a<2;++a)camera[a]=row.hand.visible[a]+row.automatic.visible[a];
  row.age_ms=last_?ms(ready,last_time_):0.f;
  if(row.age_ms>=96.f || row.age_ms<0)reset();
  std::optional<Detection> selected;
  if(last_ && lock){
    for(int a=0;a<2;++a)row.camera[a]=camera[a]-last_camera_[a];
    // A longer observation gap already grows the search radius. Do not also
    // shift its centre far away on the strength of a single fast sample.
    const float ahead=std::min(row.age_ms,10.f);
    const float x=last_->center_x()+velocity_[0]*ahead-row.camera[0];
    const float y=last_->center_y()+velocity_[1]*ahead-row.camera[1];
    const float reach=std::min(radius,38.f+1.65f*row.age_ms);
    float best=1e9f,second=best;
    for(const auto& d:points){
      if(d.class_id!=last_->class_id)continue;
      const float size_change=std::abs(gap(d)-gap(*last_));
      const float distance=std::hypot(d.center_x()-x,d.center_y()-y);
      if(distance>reach || size_change>std::max(24.f,.16f*gap(*last_)))continue;
      const float score=distance+1.5f*size_change;
      if(score<best){second=best;best=score;selected=d;}
      else second=std::min(second,score);
    }
    if(!selected || second-best<6.f){
      row.state=selected?SyncFrame::ambiguous:SyncFrame::holding;
      lag_ms_={};
      missing_=true;
      return {}; // No output for a guessed or stale point.
    }
  }else selected=select_target(points,center[0],center[1],preferred);
  if(!selected){reset();return {};}
  const XY error{selected->center_x()-center[0],selected->center_y()-center[1]};
  const XY world{error[0]+camera[0],error[1]+camera[1]};
  row.state=!last_?SyncFrame::acquired:missing_?SyncFrame::resumed:SyncFrame::continued;
  if(last_)row.observe_closing({last_->center_x()-center[0],last_->center_y()-center[1]},error,delay);
  // Badge separation is a proxy for apparent size, not metric depth.
  row.near_factor=ramp((near_gap(*selected)-300.f)/140.f);
  row.far_factor=selected->badges?ramp((320.f-gap(*selected))/100.f):0.f;
  // Fade out before the close ring controller starts, without changing far restraint.
  row.range_gain=selected->badges && selected->badges->ring ?
      1.f+.03f*ramp((360.f-gap(*selected))/40.f):1.f;
  if(!last_ || missing_ || row.age_ms>48.f || !lock){
    count_=0;
    segment_start_=ready;
    history_={};
    lag_ms_={};
  }
  // Compare the two halves of a short time window. An inconsistent axis
  // loses its lead immediately; no synthetic position enters the history.
  velocity_={};
  if(count_>=2){
    int first=count_-2;
    while(first>0 && ms(ready,samples_[first].t)<24.f)--first;
    const float span=ms(ready,samples_[first].t);
    int mid=first+1;
    while(mid+1<count_ && ms(ready,samples_[mid+1].t)>=span*.5f)++mid;
    const float recent=ms(ready,samples_[mid].t);
    if(span>=12.f && recent>=2.f && span-recent>=2.f){
      for(int a=0;a<2;++a){
        const float v0=(samples_[mid].world[a]-samples_[first].world[a])/(span-recent);
        const float v1=(world[a]-samples_[mid].world[a])/recent;
        const float last_step=world[a]-samples_[count_-1].world[a];
        float travel=std::abs(last_step);
        for(int j=first+1;j<count_;++j)travel+=std::abs(samples_[j].world[a]-samples_[j-1].world[a]);
        const float coherence=std::abs(world[a]-samples_[first].world[a])/std::max(1.f,travel);
        const float v=(world[a]-samples_[first].world[a])/span;
        const bool turn=v0*v1<=0 || (v*last_step<0 && std::abs(last_step)>1.f);
        const float consistency=1.f-std::abs(v1-v0)/(.05f+std::abs(v0)+std::abs(v1));
        const float signal=std::clamp((std::abs(v)*span-3.f)/5.f,0.f,1.f)*coherence*coherence;
        velocity_[a]=turn?0.f:std::clamp(v,-3.f,3.f)*consistency*signal;
        // Only sustained, consistent motion earns the full delay window.
        const float steady=std::clamp((consistency-.65f)/.30f,0.f,1.f)*std::clamp((span-14.f)/10.f,0.f,1.f);
        // Compare the latest displacement with the earlier trend. Ignore
        // subpixel/rounding noise. A hint only shortens extrapolation; it
        // cannot change identity, velocity history or position feedback.
        const float discrepancy=std::abs(last_step-v0*row.age_ms);
        const float surprise=std::clamp((discrepancy-4.f)/8.f,0.f,1.f);
        // Only brake an old prediction that is outrunning the observation.
        // Acceleration and reversals already have their own visual response.
        const float slower=std::clamp((std::abs(v0*row.age_ms)-std::abs(last_step)-4.f)/8.f,0.f,1.f);
        if(velocity_[a]!=0)row.key_cut[a]=.30f*row.keys.hint[a]*slower;
        // A relative stop is visible even without a key or a known depth.
        // The close-range model gives the most recent observation more
        // weight. Ignore small steps and limit the effect to extrapolation.
        const float expected=std::abs(v0)*row.age_ms;
        const float slowdown=std::clamp((expected-std::abs(last_step)-1.5f)/std::max(3.f,expected-1.5f),0.f,1.f);
        // Require agreement over the three preceding intervals. A noisy
        // single jump followed by a quiet frame is not an abrupt stop.
        float stable_speed=count_>=4?std::abs(v0):0.f;
        for(int j=count_-1;j>=count_-3 && stable_speed>0;--j){
          const float prior_dt=ms(samples_[j].t,samples_[j-1].t);
          const float prior_step=samples_[j].world[a]-samples_[j-1].world[a];
          stable_speed=prior_dt>0 && prior_step*v0>0 ?
            std::min(stable_speed,std::abs(prior_step)/prior_dt):0.f;
        }
        const float evidence=std::clamp((stable_speed-.65f)/.30f,0.f,1.f)*
                             std::clamp((expected-3.f)/3.f,0.f,1.f);
        row.brake[a]=turn?0.f:slowdown*evidence*(.45f+.45f*row.near_factor);
        const float reliability=steady*(1.f-surprise);
        row.confidence[a]=turn?0.f:consistency*signal*(1.f-row.key_cut[a]);
        const float horizon=std::min(delay,48.f)*(.45f+.55f*steady)+std::min(row.age_ms,10.f);
        // Suppress unreliable large leads, not small corrections on a noisy
        // but coherent path. A steady 500 px/s track needs ~29 px at 58 ms.
        const float risk=std::max(surprise,std::clamp((std::abs(velocity_[a])*horizon-26.f)/14.f,0.f,1.f));
        const float scale=1.f-(.35f+.25f*row.near_factor)*(1.f-reliability)*risk;
        // A fast close pass can look linear over 24 ms. Give a large lead
        // full weight only if the same direction held over a longer window.
        float support=1.f;
        if(row.near_factor>0 && std::abs(velocity_[a]*horizon)>16.f){
          int older=first;
          while(older>0 && ms(ready,samples_[older].t)<48.f)--older;
          const float duration=ms(ready,samples_[older].t);
          const float trend=(world[a]-samples_[older].world[a])/duration;
          const float agreement=std::clamp(trend/velocity_[a],0.f,1.f);
          support=agreement*std::clamp((duration-24.f)/20.f,0.f,1.f);
        }
        const float large=std::clamp((std::abs(velocity_[a]*horizon)-16.f)/16.f,0.f,1.f);
        const float visual=std::min(scale,1.f-row.brake[a])*(1.f-.35f*row.near_factor*large*(1.f-support));
        row.lead[a]=std::clamp(velocity_[a]*horizon,-40.f,40.f)*visual*(1.f-row.key_cut[a]);
      }
    }
  }
  row.velocity=velocity_;
  // Reuse only real points in this uninterrupted history. Full weight for
  // 48 ms after contact, then fade out by 96 ms, regardless of frame rate.
  float contact=0.f;
  for(int i=count_-1;i>=0 && ms(ready,samples_[i].t)<=96.f;--i){
    const auto& e=samples_[i].error;
    if(e[0]*e[0]+e[1]*e[1]<=20.f*20.f){
      contact=ramp((96.f-ms(ready,samples_[i].t))/48.f);
      break;
    }
  }
  // Only confirmed close ring tracks. Fade in before the 396 px plateau
  // so a one-pixel badge change cannot switch the controller abruptly.
  const float close=remember && count_ && selected->badges && selected->badges->ring ?
      ramp((gap(*selected)-360.f)/36.f):0.f;
  const float blend=close>0 && row.policy!=NearPolicy::near2 ?
      ramp((gap(*selected)-384.f)/12.f):0.f;
  const bool tight=row.policy==NearPolicy::tight;
  // Let the first approach turn freely until contact. Use elapsed track
  // time, independent of how quickly the sample buffer fills.
  const float settle=std::max(contact,ramp((ms(ready,segment_start_)-90.f)/30.f));
  for(int a=0;a<2;++a){
    // Short-window velocity still drives association. Only extrapolate
    // through the centre if the longer path really moved in that direction.
    const float d=std::abs(error[a]);
    auto& h=history_[a];
    const auto sent=row.automatic.counts[a]-previous_counts_[a];
    previous_counts_[a]=row.automatic.counts[a];
    // The common guard attenuates a second quick reversal. Close rings
    // also ease the first counterstep after a large actual send.
    if(remember && count_){
      h.since_send+=row.age_ms;
      h.since_turn+=row.age_ms;
      // A significant send is five counts OR five projected pixels.
      if(std::abs(sent)*std::max(1.f,row.automatic.scale[a])>=5.f){
        if(h.direction*sent<0 && h.since_send<=80.f)h.since_turn=row.age_ms;
        h.direction=sent>0?1:-1;
        h.since_send=row.age_ms;
      }
      if(h.since_send<=80.f && error[a]*h.direction<0)
        row.turn_cut[a]=.7f*ramp((260.f-h.since_turn)/60.f)*ramp((80.f-d)/30.f);
    }
    float path=0,span=0,trend=0,lag=d;
    float low=error[a],high=low;
    int oldest=count_;
    for(int i=count_-1;i>=0;--i){
      const auto& p=samples_[i];
      path+=std::abs((i==count_-1?world[a]:samples_[i+1].world[a])-p.world[a]);
      if(span<40.f)lag=std::min(lag,std::copysign(1.f,error[a])*p.error[a]);
      span=ms(ready,p.t);
      trend=world[a]-p.world[a];
      low=std::min(low,p.error[a]);high=std::max(high,p.error[a]);
      oldest=i;
      if(span>=64.f)break;
    }
    const float straight=ramp(std::abs(trend)/std::max(1.f,path));
    const float sustained=ramp((span-24.f)/32.f)*straight*straight*
        ramp((std::abs(trend)-6.f)/14.f)*(trend*velocity_[a]>0?1.f:0.f);
    const float quiet=1.f-ramp((d-6.f)/20.f);
    row.restraint[a]=std::max(row.far_factor,quiet)*(1.f-sustained)*ramp((56.f-d)/36.f);
    row.lead[a]*=1.f-row.restraint[a];
    if(contact>0 && selected->badges && row.far_factor<1.f){
      const float step=world[a]-samples_[count_-1].world[a];
      const float adjusted=retention_lead(row,a,error[a],span,trend,straight,step,delay,contact);
      row.hold_delta[a]=adjusted-row.lead[a];
      row.lead[a]=adjusted;
    }
    // A stalled view and a target matching our movement are observationally
    // ambiguous. Withdraw only extra pursuit, never queue or cancel motion.
    if(!remember || oldest==count_ || span<48.f || lag<=20.f || row.near_factor<=0.f){
      h.stall=0;
    }else{
      // Require both program movement and net camera travel in the requested
      // direction; manual counter-motion alone is not evidence of a stall.
      const auto& past=samples_[oldest];
      const float net=trend-(error[a]-past.error[a]);
      const float automatic=row.automatic.visible[a]-past.automatic[a];
      const float along=std::copysign(1.f,error[a]);
      const float expected=std::min(automatic*along,net*along);
      const float evidence=ramp((expected-10.f)/10.f)*
          ramp((.4f*expected-(high-low))/std::max(3.f,.25f*expected));
      h.stall=std::max(evidence,h.stall-row.age_ms/80.f);
    }
    row.stall[a]=h.stall;
    // Remember time spent behind, never unsent movement. lag is the
    // smallest same-side error in the recent observation window.
    row.pursuit[a]=row.near_factor*ramp((span-24.f)/16.f)*ramp((lag-12.f)/24.f)*
                   (1.f-row.closing[a])*(a?1.f:.75f);
    if(!remember || row.near_factor<=0 || span<40.f || lag<=20.f || h.stall>=.5f){
      lag_ms_[a]=0;
    }else{
      const float dt=std::min(row.age_ms,16.f);
      lag_ms_[a]=std::clamp(lag_ms_[a]+dt*(1.f-4.f*row.closing[a]-3.f*h.stall),0.f,160.f);
      row.catchup_gain[a]=16.f*(lag_ms_[a]/160.f);
    }
    if(close>0.f){
      if(error[a]*h.direction<0){
        // Ease the stronger vertical chase across a wider reversal band.
        const float release=a==1?100.f:80.f;
        const float recent=ramp((150.f-h.since_send)/70.f);
        const float back=recent*ramp((release-d)/30.f);
        const float band=tight?(a?122.f:103.f):140.f;
        const float near_back=recent*ramp((band-d)/30.f);
        row.turn_cut[a]=std::max(row.turn_cut[a],
          std::lerp(close*.95f*back,(tight?.95f:.98f)*near_back,blend)*settle);
      }
      if(a==1){
        // Start gently; a sustained same-side offset earns the full rate.
        // Back off on approach or when the camera may be unresponsive.
        const float support=std::lerp(1.f,ramp((lag-4.f)/20.f),.35f);
        row.near_chase_y=close*ramp(d/20.f)*support*(1.f-row.closing[a])*ramp(1.f-2.f*h.stall);
      }
      if(blend>0 && row.state==SyncFrame::continued){
        const float weight=blend*ramp(1.f-2.f*h.stall)*ramp((span-10.f)/10.f);
        if(weight>0){
          row.approach[a]=weight;
          float target_lead=near_lead(row,a,ready,error[a],world[a]);
          if(row.policy==NearPolicy::hold && gap(*selected)>=396.f && lag>0.f){
            // Only follow a sustained same-side miss backed by camera-corrected
            // motion. This is a bounded change to one request, never an integral.
            const float side=std::copysign(1.f,error[a]);
            const float steady=ramp((ms(ready,segment_start_)-150.f)/30.f)*
                ramp(lag/18.f)*ramp((span-24.f)/16.f)*weight;
            const float support=steady*(1.f-row.closing[a])*(1.f-row.turn_cut[a])*
                ramp((trend*side-12.f)/38.f);
            const float extra=side*support*std::min(16.f,.5f*lag);
            target_lead+=extra;
            row.hold_px[a]=weight*extra;
          }
          row.lead[a]=std::lerp(row.lead[a],target_lead,weight);
          const float entry=(1.f-ramp((ms(ready,segment_start_)-120.f)/40.f))*ramp((span-30.f)/10.f);
          row.turn_cut[a]*=1.f-weight*(tight?1.f:entry);
        }
      }
    }
    // Do not reverse an existing correction in anticipation of a crossing.
    const float requested=error[a]+row.lead[a];
    row.command[a]=(requested*error[a]<0 && std::abs(error[a])>2.f)?0.f:requested;
  }
  if(count_==int(samples_.size())){
    std::move(samples_.begin()+1,samples_.end(),samples_.begin());--count_;
  }
  samples_[count_++]={ready,world,error,row.automatic.visible};
  last_=selected;last_camera_=camera;last_time_=ready;missing_=false;
  return selected;
}
}
