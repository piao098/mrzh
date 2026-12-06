#include "mouse_output.hpp"
#include <algorithm>
#include <windows.h>

namespace mrzh {
void MouseOutput::configure(float scale,float max_step){scale_=std::clamp(scale,0.0F,2.0F);max_step_=std::clamp(max_step,1.0F,50.0F);}
MouseMoveResult MouseOutput::move(float x,float y){
  const auto delta=motion_.step(x,y,scale_,max_step_);if(delta[0]==0&&delta[1]==0)return MouseMoveResult::idle;
  INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=delta[0];input.mi.dy=delta[1];input.mi.dwFlags=MOUSEEVENTF_MOVE;
  return SendInput(1,&input,sizeof(input))==1?MouseMoveResult::sent:MouseMoveResult::send_failed;
}
void MouseOutput::reset(){motion_.reset();}
}
