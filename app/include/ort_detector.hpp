#pragma once
#include <memory>
#include <string>
#include <vector>
#include <onnxruntime_cxx_api.h>
#include "core.hpp"
#include "dxgi_capture.hpp"
namespace mrzh {
class OrtDetector {
 public:
  OrtDetector(const std::wstring& model_path,int input_size,float confidence,float iou_threshold,bool use_cuda);
  std::vector<Detection> infer(const Frame& frame,double& inference_ms);
  const std::string& provider() const{return provider_;}
  void set_thresholds(float confidence,float iou_threshold){confidence_=confidence;iou_threshold_=iou_threshold;}
 private:
  std::vector<float> preprocess(const Frame& frame) const;
  void create_session(const std::wstring& model_path,bool use_cuda);
  Ort::Env environment_{ORT_LOGGING_LEVEL_WARNING,"mrzh"};
  std::unique_ptr<Ort::Session> session_;
  int input_size_; float confidence_,iou_threshold_;
  std::string provider_="CPUExecutionProvider",input_name_,output_name_;
};
}
