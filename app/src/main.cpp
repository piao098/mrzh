#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include "config.hpp"
#include "core.hpp"
#include "dxgi_capture.hpp"
#include "ort_detector.hpp"
#include "preview.hpp"
int main(int argc,char** argv){
 try{
  std::string config_path="configs/default.ini";int frame_limit=0;bool headless=false,force_cpu=false;
  for(int i=1;i<argc;++i){const std::string arg=argv[i];if(arg=="--config"&&i+1<argc)config_path=argv[++i];else if(arg=="--frames"&&i+1<argc)frame_limit=std::stoi(argv[++i]);else if(arg=="--headless")headless=true;else if(arg=="--cpu")force_cpu=true;}
  mrzh::Config config(config_path);std::filesystem::path model=config.get("model","path","models/mrzh-fix.onnx");if(model.is_relative())model=std::filesystem::absolute(model);
  const int width=config.get_int("capture","width",640),height=config.get_int("capture","height",640);
  mrzh::DxgiCapture capture(config.get_int("capture","output_index",0),width,height);
  mrzh::OrtDetector detector(model.wstring(),config.get_int("model","input_size",320),config.get_float("model","confidence",0.45F),config.get_float("model","iou",0.45F),config.get_bool("model","use_cuda",true)&&!force_cpu);
  const float max_output=config.get_float("control","max_output",80),deadzone=config.get_float("control","deadzone",1.5F);
  mrzh::PDController controller_x(config.get_float("control","kp_x",0.37F),config.get_float("control","kd_x",0.5F),max_output,deadzone),controller_y(config.get_float("control","kp_y",0.28F),config.get_float("control","kd_y",0.5F),max_output,deadzone);
  mrzh::KalmanTracker tracker(config.get_float("tracking","process_noise",18),config.get_float("tracking","measurement_noise",12));
  std::unique_ptr<mrzh::PreviewWindow> preview;if(!headless&&config.get_bool("display","preview",true))preview=std::make_unique<mrzh::PreviewWindow>(width,height);
  std::cout<<"provider="<<detector.provider()<<" model="<<model.string()<<" output_enabled=false\n";
  auto previous=std::chrono::steady_clock::now();int frames=0;
  while(frame_limit<=0||frames<frame_limit){
   if(preview&&!preview->pump())break;mrzh::Frame frame;std::string error;if(!capture.grab(frame,config.get_int("capture","timeout_ms",100),error)){if(!error.empty())throw std::runtime_error(error);continue;}
   const auto now=std::chrono::steady_clock::now();const float dt=std::chrono::duration<float>(now-previous).count();previous=now;double inference_ms=0;auto detections=detector.infer(frame,inference_ms);
   auto target=mrzh::select_target(detections,frame.width*0.5F,frame.height*0.5F,0);std::optional<std::array<float,2>> predicted;float control_x=0,control_y=0;
   if(target){predicted=tracker.update(target->center_x(),target->center_y(),dt);control_x=controller_x.step((*predicted)[0]-frame.width*0.5F,dt);control_y=controller_y.step((*predicted)[1]-frame.height*0.5F,dt);}
   ++frames;const int print_every=config.get_int("display","print_every",30);if(frames==1||frames%print_every==0)std::cout<<"frame="<<frames<<" detections="<<detections.size()<<" inference_ms="<<inference_ms<<" control="<<control_x<<','<<control_y<<'\n';
   if(preview)preview->update(frame,detections,target,predicted,control_x,control_y);
  }
  std::cout<<"completed_frames="<<frames<<'\n';return 0;
 }catch(const std::exception& e){std::cerr<<"fatal: "<<e.what()<<'\n';return 1;}
}
