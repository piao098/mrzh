#include "core.hpp"
#include "feedback.hpp"
#include <algorithm>
#include <cmath>

namespace mrzh {
float iou(const Detection& a, const Detection& b) {
  const float left = std::max(a.x1, b.x1), top = std::max(a.y1, b.y1);
  const float right = std::min(a.x2, b.x2), bottom = std::min(a.y2, b.y2);
  const float intersection = std::max(0.0F, right-left) * std::max(0.0F, bottom-top);
  const float area_a = std::max(0.0F, a.x2-a.x1) * std::max(0.0F, a.y2-a.y1);
  const float area_b = std::max(0.0F, b.x2-b.x1) * std::max(0.0F, b.y2-b.y1);
  const float total = area_a + area_b - intersection;
  return total > 0 ? intersection / total : 0;
}

std::vector<Detection> nms(std::vector<Detection> detections, float threshold) {
  std::sort(detections.begin(), detections.end(), [](const auto& a, const auto& b){ return a.confidence > b.confidence; });
  std::vector<Detection> kept;
  std::vector<bool> removed(detections.size(), false);
  for (size_t i=0; i<detections.size(); ++i) {
    if (removed[i]) continue;
    kept.push_back(detections[i]);
    for (size_t j=i+1; j<detections.size(); ++j)
      if (!removed[j] && detections[i].class_id == detections[j].class_id && iou(detections[i], detections[j]) > threshold) removed[j] = true;
  }
  return kept;
}

std::optional<Detection> select_target(const std::vector<Detection>& detections, float cx, float cy, int preferred_class) {
  const Detection* best = nullptr;
  float best_distance = 0;
  bool preferred_found = false;
  for (const auto& item : detections) {
    const bool preferred = item.class_id == preferred_class;
    if (preferred_found && !preferred) continue;
    const float dx = item.center_x()-cx, dy = item.center_y()-cy, distance = dx*dx + dy*dy;
    if (!best || (preferred && !preferred_found) || distance < best_distance) {
      best = &item; best_distance = distance; preferred_found = preferred;
    }
  }
  return best ? std::optional<Detection>(*best) : std::nullopt;
}
namespace {
constexpr std::array<int,512> kAimmyPermutation{
151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,140,36,103,30,69,142,8,99,37,240,21,10,23,190,6,148,
247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,57,177,33,88,237,149,56,87,174,20,125,136,171,168,68,175,
74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,60,211,133,230,220,105,92,41,55,46,245,40,244,102,143,54,
65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,200,196,135,130,116,188,159,86,164,100,109,198,173,186,3,64,
52,217,226,250,124,123,5,202,38,147,118,126,255,82,85,212,207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,
119,248,152,2,44,154,163,70,221,153,101,155,167,43,172,9,129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,
218,246,97,228,251,34,242,193,238,210,144,12,191,179,162,241,81,51,145,235,249,14,239,107,49,192,214,31,181,199,106,157,
184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,222,114,67,29,24,72,243,141,128,195,78,66,215,61,156,180,
151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,140,36,103,30,69,142,8,99,37,240,21,10,23,190,6,148,
247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,57,177,33,88,237,149,56,87,174,20,125,136,171,168,68,175,
74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,60,211,133,230,220,105,92,41,55,46,245,40,244,102,143,54,
65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,200,196,135,130,116,188,159,86,164,100,109,198,173,186,3,64,
52,217,226,250,124,123,5,202,38,147,118,126,255,82,85,212,207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,
119,248,152,2,44,154,163,70,221,153,101,155,167,43,172,9,129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,
218,246,97,228,251,34,242,193,238,210,144,12,191,179,162,241,81,51,145,235,249,14,239,107,49,192,214,31,181,199,106,157,
184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,222,114,67,29,24,72,243,141,128,195,78,66,215,61,156,180};
double fade(double t){return t*t*t*(t*(t*6-15)+10);}
double lerp(double a,double b,double t){return a+t*(b-a);}
double grad(int hash,double x,double y){const int h=hash&15;const double u=h<8?x:y;const double v=h<4?y:(h==12||h==14?x:0);return ((h&1)==0?u:-u)+((h&2)==0?v:-v);}
double noise(double x,double y){const int xi=static_cast<int>(std::floor(x))&255,yi=static_cast<int>(std::floor(y))&255;x-=std::floor(x);y-=std::floor(y);const double u=fade(x),v=fade(y);const int a=kAimmyPermutation[xi]+yi,aa=kAimmyPermutation[a],ab=kAimmyPermutation[a+1],b=kAimmyPermutation[xi+1]+yi,ba=kAimmyPermutation[b],bb=kAimmyPermutation[b+1];return lerp(lerp(grad(kAimmyPermutation[aa],x,y),grad(kAimmyPermutation[ba],x-1,y),u),lerp(grad(kAimmyPermutation[ab],x,y-1),grad(kAimmyPermutation[bb],x-1,y-1),u),v);}
}

AimmyPointerMotion::AimmyPointerMotion(AimmyPath path,float sensitivity,bool ema_enabled,float ema_smoothing,float exponential_edge_boost,float exponential_min_speed):path_(path),sensitivity_(sensitivity),ema_smoothing_(ema_smoothing),exponential_edge_boost_(exponential_edge_boost),exponential_min_speed_(exponential_min_speed),ema_enabled_(ema_enabled){configure(path,sensitivity,ema_enabled,ema_smoothing,exponential_edge_boost,exponential_min_speed);}
void AimmyPointerMotion::configure(AimmyPath path,float sensitivity,bool ema_enabled,float ema_smoothing,float exponential_edge_boost,float exponential_min_speed){if(path_!=path){reset();path_=path;}sensitivity_=std::clamp(sensitivity,0.01F,1.0F);ema_enabled_=ema_enabled;ema_smoothing_=std::clamp(ema_smoothing,0.01F,1.0F);exponential_edge_boost_=std::clamp(exponential_edge_boost,1.0F,100.0F);exponential_min_speed_=std::clamp(exponential_min_speed,0.0F,10.0F);}
std::array<float,2> AimmyPointerMotion::command(AimmyPath path,float x,float y,float sensitivity,float,float exponential_min_speed){
  const double progress=1.0-std::clamp(static_cast<double>(sensitivity),0.01,1.0);
  if(path==AimmyPath::linear)return {static_cast<float>(x*progress),static_cast<float>(y*progress)};
  if(path==AimmyPath::exponential||path==AimmyPath::axis_exponential){
    const double t=progress+0.2,factor=t*t*t;
    const double floor=path==AimmyPath::exponential?std::clamp(static_cast<double>(exponential_min_speed),0.0,10.0):0.0;
    const auto component=[&](double error){
      const double raw=error*factor,minimum=std::min(std::abs(error),floor);
      return static_cast<float>(std::abs(raw)<minimum?std::copysign(minimum,error):raw);
    };
    return {component(x),component(y)};
  }
  if(path==AimmyPath::perlin_noise){const double base_x=x*progress,base_y=y*progress,noise_x=noise(progress*0.5,0)*20,noise_y=noise(progress*0.5,100)*20;double perpendicular_x=-y,perpendicular_y=x;const double length=std::hypot(perpendicular_x,perpendicular_y);if(length>0){perpendicular_x/=length;perpendicular_y/=length;}return {static_cast<float>(base_x+perpendicular_x*noise_x+noise_y*0.3),static_cast<float>(base_y+perpendicular_y*noise_x+noise_y*0.3)};}
  const double factor=progress*progress*(3.0-2.0*progress);return {static_cast<float>(x*factor),static_cast<float>(y*factor)};
}
int AimmyPointerMotion::Axis::step(float command,float error,int jitter,float smoothing,float frames,double gain){
  const int current_direction=(error>0)-(error<0);if(std::abs(error)<=0.5F){reset();return 0;}const double magnitude=std::abs(static_cast<double>(error));if(current_direction!=direction){reset();direction=current_direction;}if(frames==0)return 0;
  const double speed=std::clamp(static_cast<double>(command)*current_direction,0.0,magnitude);if(filtered==0||speed==0||smoothing>=1)filtered=speed;else filtered+=(1-std::pow(1-std::clamp(static_cast<double>(smoothing),0.0,1.0),frames))*(speed-filtered);
  const int jitter_limit=static_cast<int>(std::abs(filtered)/2);
  jitter=std::clamp(jitter,-jitter_limit,jitter_limit);
  const double adjusted=std::clamp(filtered+current_direction*jitter,0.0,magnitude);
  const double delta=frames==1?adjusted:magnitude*(1-std::pow(1-adjusted/magnitude,frames));
  const double ceiling=std::min(std::floor(magnitude+.5),std::max(1.,150.*frames));
  const double desired=std::min(ceiling,gain*delta+remainder);
  const int output=static_cast<int>(desired);
  remainder=desired-output;
  return current_direction*output;
}
namespace {
double blend(double t){t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);}
}
double AimmyPointerMotion::Turn::weight(float error,float dt){
  const int next=(error>0)-(error<0);
  if(!next)return 0.;
  // Full authority on acquisition. After a sign change let a persistent
  // offset recover smoothly; a large displacement bypasses the ramp.
  constexpr float turn_seconds=.080f;
  if(next!=sign)elapsed=sign?0.f:turn_seconds;
  else elapsed=std::min(turn_seconds,elapsed+std::max(dt,0.f));
  sign=next;
  return std::max(blend(elapsed/turn_seconds),blend(std::abs(error)/100.));
}
std::array<float,2> AimmyPointerMotion::output(float x,float y,float dt,int jitter_x,int jitter_y,
                                             std::array<float,2> unseen,float y_scale){
  y_scale=std::clamp(y_scale,.1f,2.f);
  const auto counts=step(x,y,x,y,dt,jitter_x,jitter_y,unseen,y_scale);
  return {float(counts[0]),counts[1]*(uses_fine(path_)?1.f:y_scale)};
}
std::array<int,2> AimmyPointerMotion::step(float target_x,float target_y,float observed_x,float observed_y,float dt,int jitter_x,int jitter_y,std::array<float,2> unseen,float fine_y_scale){
  const float x_error=observed_x,y_error=observed_y;
  if(uses_feedback(path_)){
    target_x=observed_x=SentMotion::residual(observed_x,unseen[0]);
    target_y=observed_y=SentMotion::residual(observed_y,unseen[1]);
  }
  const bool acquiring=!has_previous_;
  const float frames=acquiring?1.0F:std::clamp(60.0F*std::max(0.0F,dt),0.0F,4.0F);
  has_previous_=true;
  const auto curve=uses_feedback(path_)?AimmyPath::axis_exponential:path_;
  const auto value=command(curve,target_x,target_y,sensitivity_,exponential_edge_boost_,exponential_min_speed_);
  const float smoothing=ema_enabled_?ema_smoothing_:1.0F;
  if(uses_fine(path_)){
    // A small counterstep is less reliable while the previous move is
    // arriving. A large change can still turn immediately.
    const auto gain=[&](float error,float credit,double extra){
      const double d=std::abs(error);
      const double edge=1.+(exponential_edge_boost_-1.)*blend(d/160.);
      if(error*credit<0)return edge*blend(d/90.);
      // Ease out before the sender's 50% limit. At that limit the
      // outstanding credit equals the residual, not the original error.
      const double used=std::abs(credit)/std::max(1.,d);
      return (edge+extra*(1.-blend(d/120.)))*(1.-blend((used-.4)/.6));
    };
    // Smooth uneven frame spacing, never position. Do not carry a long
    // acquisition interval into a new track or move on a zero time step.
    const float interval=std::clamp(60.f*dt,0.f,1.5f);
    if(interval>0)cadence_=cadence_==0?interval:cadence_+.25f*(interval-cadence_);
    // Preserve the original first-step timing for large acquisitions only.
    const auto timing=[&](float error){
      if(interval<=0)return 0.f;
      if(!acquiring)return cadence_;
      return cadence_+float(blend(std::abs(error)/120.))*(frames-cadence_);
    };
    const double proximity=uses_close_range(path_) ? SentMotion::proximity({x_error,y_error}) : 0.;
    const double near_gain=path_==AimmyPath::rapid ? 2.1 : 1.4;
    const auto response=[&](Turn& turn,float error,float residual,float credit,double extra){
      const double original=gain(residual,credit,extra)*turn.weight(error,dt);
      if(proximity==0 || std::abs(error)<=2.f)return original;
      // Credit was already subtracted from the error. Ease off only near
      // the actual send ceiling. A single sign flip cannot trigger a kick.
      const double used=std::max(0.,double(credit)/error);
      const double room=blend((SentMotion::close_share-used)/.15);
      const double recovery=blend(turn.elapsed/.048);
      // Reduce a reversal in proportion to the old motion still in flight.
      const double opposite=std::max(0.,-double(credit)/error);
      const double faster=(1.+extra)*near_gain*room*recovery/(1.+opposite);
      return original+proximity*(faster-original);
    };
    const double gx=response(turn_x_,x_error,observed_x,unseen[0],1.3);
    const double gy=response(turn_y_,y_error,observed_y,unseen[1],2.2);
    // Accumulate fractions in final mouse counts, before integer rounding.
    return {x_.step(value[0],observed_x,jitter_x,smoothing,timing(observed_x),gx),
            y_.step(value[1],observed_y,jitter_y,smoothing,timing(observed_y),gy*fine_y_scale)};
  }
  std::array<int,2> output{x_.step(value[0],observed_x,jitter_x,smoothing,frames),
                           y_.step(value[1],observed_y,jitter_y,smoothing,frames)};
  if(curve==AimmyPath::exponential||curve==AimmyPath::axis_exponential){
    const auto boost=[&](int delta,double distance){
      const double t=std::clamp(distance/160.0,0.0,1.0);
      const double gain=1.0+(exponential_edge_boost_-1.0)*t*t*(3.0-2.0*t);
      return std::clamp(static_cast<int>(std::lround(delta*gain)),-600,600);
    };
    if(curve==AimmyPath::axis_exponential){
      // A large error on one axis must not amplify noise on the other.
      output[0]=boost(output[0],std::abs(target_x));
      output[1]=boost(output[1],std::abs(target_y));
    }else{
      const double radius=std::hypot(target_x,target_y);
      for(auto& axis:output)axis=boost(axis,radius);
    }
  }
  return output;
}
void AimmyPointerMotion::reset(){
  has_previous_=false;x_.reset();y_.reset();
  turn_x_={};turn_y_={};cadence_=0;
}

std::optional<Detection> TargetLock::select(const std::vector<Detection>& detections,float center_x,float center_y,int preferred_class,bool enabled,float radius,int lost_tolerance){
  if(!enabled){reset();return select_target(detections,center_x,center_y,preferred_class);}
  if(locked_target_){
    const Detection* best=nullptr;float best_distance=0;const float radius_squared=radius*radius;
    for(const auto& item:detections){if(item.class_id!=locked_target_->class_id)continue;const float dx=item.center_x()-locked_target_->center_x(),dy=item.center_y()-locked_target_->center_y(),distance=dx*dx+dy*dy;if(distance>radius_squared)continue;if(!best||distance<best_distance){best=&item;best_distance=distance;}}
    if(best){locked_target_=*best;lost_frames_=0;return locked_target_;}
    if(++lost_frames_<=std::max(0,lost_tolerance))return std::nullopt;
    reset();
  }
  auto selected=select_target(detections,center_x,center_y,preferred_class);if(selected){locked_target_=selected;lost_frames_=0;}return selected;
}
void TargetLock::reset(){locked_target_.reset();lost_frames_=0;}

KalmanTracker::KalmanTracker(float process_noise, float measurement_noise)
  : process_noise_(process_noise), measurement_noise_(measurement_noise) {
  for (int i=0; i<4; ++i) covariance_[i][i] = 100;
}
void KalmanTracker::configure(float process_noise,float measurement_noise){process_noise_=process_noise;measurement_noise_=measurement_noise;}
void KalmanTracker::reset(){initialized_=false;state_={};covariance_={};for(int i=0;i<4;++i)covariance_[i][i]=100;}
std::array<float,2> KalmanTracker::update(float mx, float my, float dt_value) {
  const double dt = std::clamp(static_cast<double>(dt_value), 0.001, 0.25);
  if (!initialized_) { state_[0]=mx; state_[1]=my; initialized_=true; return {mx,my}; }
  const std::array<std::array<double,4>,4> transition{{{{1,0,dt,0}},{{0,1,0,dt}},{{0,0,1,0}},{{0,0,0,1}}}};
  std::array<double,4> predicted{};
  for (int i=0;i<4;++i) for(int j=0;j<4;++j) predicted[i]+=transition[i][j]*state_[j];
  state_=predicted;
  std::array<std::array<double,4>,4> temp{}, next{};
  for(int i=0;i<4;++i) for(int j=0;j<4;++j) for(int k=0;k<4;++k) temp[i][j]+=transition[i][k]*covariance_[k][j];
  for(int i=0;i<4;++i) for(int j=0;j<4;++j) for(int k=0;k<4;++k) next[i][j]+=temp[i][k]*transition[j][k];
  for(int i=0;i<4;++i) next[i][i]+=process_noise_*dt;
  covariance_=next;
  const double s00=covariance_[0][0]+measurement_noise_, s01=covariance_[0][1];
  const double s10=covariance_[1][0], s11=covariance_[1][1]+measurement_noise_;
  const double determinant=s00*s11-s01*s10;
  const double inv00=s11/determinant, inv01=-s01/determinant, inv10=-s10/determinant, inv11=s00/determinant;
  std::array<std::array<double,2>,4> gain{};
  for(int i=0;i<4;++i){ gain[i][0]=covariance_[i][0]*inv00+covariance_[i][1]*inv10; gain[i][1]=covariance_[i][0]*inv01+covariance_[i][1]*inv11; }
  const double rx=mx-state_[0], ry=my-state_[1];
  for(int i=0;i<4;++i) state_[i]+=gain[i][0]*rx+gain[i][1]*ry;
  const auto old=covariance_;
  for(int i=0;i<4;++i) for(int j=0;j<4;++j) covariance_[i][j]=old[i][j]-gain[i][0]*old[0][j]-gain[i][1]*old[1][j];
  return {static_cast<float>(state_[0]), static_cast<float>(state_[1])};
}
std::array<int,2> RelativeMotionAccumulator::step(float x,float y,float scale,float max_step){
  const float limit=std::max(0.0F,max_step),gain=std::max(0.0F,scale);
  remainder_x_+=std::clamp(x*gain,-limit,limit);remainder_y_+=std::clamp(y*gain,-limit,limit);
  const int move_x=static_cast<int>(remainder_x_),move_y=static_cast<int>(remainder_y_);
  remainder_x_-=static_cast<float>(move_x);remainder_y_-=static_cast<float>(move_y);
  return {move_x,move_y};
}
void RelativeMotionAccumulator::reset(){remainder_x_=0;remainder_y_=0;}
}
