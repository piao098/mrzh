#include "ort_detector.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <stdexcept>
namespace mrzh {
OrtDetector::OrtDetector(const std::wstring& model_path,int input_size,float confidence,float iou_threshold,bool use_cuda)
  :input_size_(input_size),confidence_(confidence),iou_threshold_(iou_threshold){
  create_session(model_path,use_cuda);
  Ort::AllocatorWithDefaultOptions allocator;
  auto input=session_->GetInputNameAllocated(0,allocator), output=session_->GetOutputNameAllocated(0,allocator);
  input_name_=input.get(); output_name_=output.get();
  if(session_->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape()!=std::vector<int64_t>({1,3,input_size_,input_size_})) throw std::runtime_error("model input shape mismatch");
  if(session_->GetOutputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape()!=std::vector<int64_t>({1,6,2100})) throw std::runtime_error("model output shape must be [1,6,2100]");
  if(provider_=="CUDAExecutionProvider"){
    try{
      std::vector<float> zero(static_cast<size_t>(3)*input_size_*input_size_);const std::array<int64_t,4> shape{1,3,input_size_,input_size_};
      auto memory=Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault);auto tensor=Ort::Value::CreateTensor<float>(memory,zero.data(),zero.size(),shape.data(),shape.size());
      const char* inputs[]{input_name_.c_str()};const char* outputs[]{output_name_.c_str()};session_->Run(Ort::RunOptions{nullptr},inputs,&tensor,1,outputs,1);
    }catch(const Ort::Exception&){create_session(model_path,false);provider_="CPUExecutionProvider (CUDA warmup failed)";}
  }
}
void OrtDetector::create_session(const std::wstring& model_path,bool use_cuda){
  auto options=[](bool cuda){Ort::SessionOptions result;result.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);result.SetIntraOpNumThreads(1);if(cuda){OrtCUDAProviderOptions value{};value.device_id=0;result.AppendExecutionProvider_CUDA(value);}return result;};
  if(use_cuda){try{auto value=options(true);session_=std::make_unique<Ort::Session>(environment_,model_path.c_str(),value);provider_="CUDAExecutionProvider";return;}catch(const Ort::Exception&){provider_="CPUExecutionProvider (CUDA unavailable)";}}
  auto value=options(false);session_=std::make_unique<Ort::Session>(environment_,model_path.c_str(),value);provider_="CPUExecutionProvider";
}
std::vector<float> OrtDetector::preprocess(const Frame& frame) const{
  std::vector<float> tensor(static_cast<size_t>(3)*input_size_*input_size_);
  for(int y=0;y<input_size_;++y){
    const float sy=(y+0.5F)*frame.height/input_size_-0.5F; const int y0=std::clamp(static_cast<int>(std::floor(sy)),0,frame.height-1),y1=std::min(y0+1,frame.height-1); const float fy=sy-std::floor(sy);
    for(int x=0;x<input_size_;++x){
      const float sx=(x+0.5F)*frame.width/input_size_-0.5F; const int x0=std::clamp(static_cast<int>(std::floor(sx)),0,frame.width-1),x1=std::min(x0+1,frame.width-1); const float fx=sx-std::floor(sx);
      const size_t p[4]{(static_cast<size_t>(y0)*frame.width+x0)*4,(static_cast<size_t>(y0)*frame.width+x1)*4,(static_cast<size_t>(y1)*frame.width+x0)*4,(static_cast<size_t>(y1)*frame.width+x1)*4};
      for(int c=0;c<3;++c){const int bc=2-c;const float top=frame.bgra[p[0]+bc]*(1-fx)+frame.bgra[p[1]+bc]*fx;const float bottom=frame.bgra[p[2]+bc]*(1-fx)+frame.bgra[p[3]+bc]*fx;tensor[static_cast<size_t>(c)*input_size_*input_size_+static_cast<size_t>(y)*input_size_+x]=(top*(1-fy)+bottom*fy)/255.0F;}
    }
  }
  return tensor;
}
std::vector<Detection> OrtDetector::infer(const Frame& frame,double& inference_ms){
  auto data=preprocess(frame); const std::array<int64_t,4> shape{1,3,input_size_,input_size_};
  auto memory=Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault); auto tensor=Ort::Value::CreateTensor<float>(memory,data.data(),data.size(),shape.data(),shape.size());
  const char* inputs[]{input_name_.c_str()}; const char* outputs[]{output_name_.c_str()}; const auto started=std::chrono::steady_clock::now();
  auto values=session_->Run(Ort::RunOptions{nullptr},inputs,&tensor,1,outputs,1); inference_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
  const float* raw=values[0].GetTensorData<float>(); constexpr int count=2100; std::vector<Detection> candidates;
  for(int i=0;i<count;++i){const float head=raw[4*count+i],body=raw[5*count+i],score=std::max(head,body);if(score<confidence_)continue;const int cls=body>head?1:0;const float cx=raw[i]*frame.width/input_size_,cy=raw[count+i]*frame.height/input_size_,w=raw[2*count+i]*frame.width/input_size_,h=raw[3*count+i]*frame.height/input_size_;candidates.push_back({std::clamp(cx-w/2,0.0F,static_cast<float>(frame.width)),std::clamp(cy-h/2,0.0F,static_cast<float>(frame.height)),std::clamp(cx+w/2,0.0F,static_cast<float>(frame.width)),std::clamp(cy+h/2,0.0F,static_cast<float>(frame.height)),score,cls});}
  return nms(std::move(candidates),iou_threshold_);
}
}
