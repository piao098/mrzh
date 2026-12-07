#include "mouse_output.hpp"
#include <algorithm>
#include <windows.h>

namespace mrzh {
void MouseOutput::configure(float scale,float max_step){scale_=std::clamp(scale,0.0F,2.0F);max_step_=std::clamp(max_step,1.0F,200.0F);}
MouseMoveResult MouseOutput::move(float x,float y){
  last_delta_=motion_.step(x,y,scale_,max_step_);if(last_delta_[0]==0&&last_delta_[1]==0)return MouseMoveResult::idle;
  INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=last_delta_[0];input.mi.dy=last_delta_[1];input.mi.dwFlags=MOUSEEVENTF_MOVE|MOUSEEVENTF_MOVE_NOCOALESCE;
  return SendInput(1,&input,sizeof(input))==1?MouseMoveResult::sent:MouseMoveResult::send_failed;
}
void MouseOutput::reset(){motion_.reset();last_delta_={};}
}
