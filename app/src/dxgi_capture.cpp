#include "dxgi_capture.hpp"
#include <algorithm>
#include <cstring>
#include <sstream>
#include <stdexcept>
namespace mrzh {
namespace {
std::string utf8(const wchar_t* text){const int size=WideCharToMultiByte(CP_UTF8,0,text,-1,nullptr,0,nullptr,nullptr);if(size<=1)return {};std::string result(static_cast<size_t>(size),'\0');WideCharToMultiByte(CP_UTF8,0,text,-1,result.data(),size,nullptr,nullptr);result.pop_back();return result;}
}
DxgiCapture::DxgiCapture(int requested_output, int requested_width, int requested_height,CaptureMargin margin):output_index_(requested_output),requested_width_(requested_width),requested_height_(requested_height),margin_(margin){initialize();}
void DxgiCapture::initialize(){
  staging_.Reset();duplication_.Reset();context_.Reset();device_.Reset();description_.clear();
  Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
  if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) throw std::runtime_error("CreateDXGIFactory1 failed");
  Microsoft::WRL::ComPtr<IDXGIAdapter1> selected_adapter;
  Microsoft::WRL::ComPtr<IDXGIOutput> selected_output;
  int flat_index=0;
  for(UINT ai=0;;++ai){
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter; if(factory->EnumAdapters1(ai,&adapter)==DXGI_ERROR_NOT_FOUND) break;
    for(UINT oi=0;;++oi){
      Microsoft::WRL::ComPtr<IDXGIOutput> output; if(adapter->EnumOutputs(oi,&output)==DXGI_ERROR_NOT_FOUND) break;
      if(flat_index++==output_index_){selected_adapter=adapter;selected_output=output;break;}
    }
    if(selected_output) break;
  }
  if(!selected_output) throw std::runtime_error("requested DXGI output was not found");
  D3D_FEATURE_LEVEL feature{}; const D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_1,D3D_FEATURE_LEVEL_11_0};
  if(FAILED(D3D11CreateDevice(selected_adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,levels,2,D3D11_SDK_VERSION,&device_,&feature,&context_))) throw std::runtime_error("D3D11CreateDevice failed");
  Microsoft::WRL::ComPtr<IDXGIOutput1> output1; if(FAILED(selected_output.As(&output1))) throw std::runtime_error("IDXGIOutput1 unavailable");
  if(FAILED(output1->DuplicateOutput(device_.Get(),&duplication_))) throw std::runtime_error("DuplicateOutput failed");
  DXGI_OUTPUT_DESC output_desc{}; selected_output->GetDesc(&output_desc);
  desktop_left_=output_desc.DesktopCoordinates.left;desktop_top_=output_desc.DesktopCoordinates.top;desktop_width_=output_desc.DesktopCoordinates.right-desktop_left_;desktop_height_=output_desc.DesktopCoordinates.bottom-desktop_top_;
  width_=std::clamp(requested_width_+2*margin_.pixels(margin_.x,desktop_height_),1,desktop_width_);
  height_=std::clamp(requested_height_+2*margin_.pixels(margin_.y,desktop_height_),1,desktop_height_);
  source_x_=(desktop_width_-width_)/2; source_y_=(desktop_height_-height_)/2;
  DXGI_ADAPTER_DESC1 adapter_desc{};selected_adapter->GetDesc1(&adapter_desc);std::ostringstream description;description<<"adapter="<<utf8(adapter_desc.Description)<<" output="<<utf8(output_desc.DeviceName)<<" desktop="<<desktop_left_<<','<<desktop_top_<<' '<<desktop_width_<<'x'<<desktop_height_<<" capture="<<capture_left()<<','<<desktop_top_+source_y_<<' '<<width_<<'x'<<height_;description_=description.str();
  D3D11_TEXTURE2D_DESC desc{}; desc.Width=width_; desc.Height=height_; desc.MipLevels=1; desc.ArraySize=1; desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM; desc.SampleDesc.Count=1; desc.Usage=D3D11_USAGE_STAGING; desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  if(FAILED(device_->CreateTexture2D(&desc,nullptr,&staging_))) throw std::runtime_error("staging texture creation failed");
}
bool DxgiCapture::recover(std::string& error) noexcept{try{initialize();error.clear();return true;}catch(const std::exception& e){error=e.what();return false;}}
CaptureResult DxgiCapture::grab(Frame& frame,int timeout_ms,std::string& error){
  error.clear();if(!duplication_) {error="DXGI duplication is not initialized";return CaptureResult::recoverable_error;}
  DXGI_OUTDUPL_FRAME_INFO info{}; Microsoft::WRL::ComPtr<IDXGIResource> resource;
  const HRESULT acquired=duplication_->AcquireNextFrame(timeout_ms,&info,&resource);
  if(acquired==DXGI_ERROR_WAIT_TIMEOUT)return CaptureResult::timeout;
  if(acquired==DXGI_ERROR_ACCESS_LOST||acquired==DXGI_ERROR_DEVICE_REMOVED||acquired==DXGI_ERROR_DEVICE_RESET||acquired==DXGI_ERROR_SESSION_DISCONNECTED){error="recoverable AcquireNextFrame failure: "+std::to_string(static_cast<unsigned long>(acquired));return CaptureResult::recoverable_error;}
  if(FAILED(acquired)){error="AcquireNextFrame failed: "+std::to_string(static_cast<unsigned long>(acquired));return CaptureResult::fatal_error;}
  Microsoft::WRL::ComPtr<ID3D11Texture2D> desktop;
  if(FAILED(resource.As(&desktop))){duplication_->ReleaseFrame();error="desktop resource conversion failed";return CaptureResult::recoverable_error;}
  D3D11_BOX box{static_cast<UINT>(source_x_),static_cast<UINT>(source_y_),0,static_cast<UINT>(source_x_+width_),static_cast<UINT>(source_y_+height_),1};
  context_->CopySubresourceRegion(staging_.Get(),0,0,0,0,desktop.Get(),0,&box);
  D3D11_MAPPED_SUBRESOURCE mapped{};
  if(FAILED(context_->Map(staging_.Get(),0,D3D11_MAP_READ,0,&mapped))){duplication_->ReleaseFrame();error="staging texture map failed";return CaptureResult::recoverable_error;}
  frame.width=width_; frame.height=height_; frame.bgra.resize(static_cast<size_t>(width_)*height_*4);
  for(int row=0;row<height_;++row) std::memcpy(frame.bgra.data()+static_cast<size_t>(row)*width_*4,static_cast<const std::uint8_t*>(mapped.pData)+static_cast<size_t>(row)*mapped.RowPitch,static_cast<size_t>(width_)*4);
  context_->Unmap(staging_.Get(),0);duplication_->ReleaseFrame();return CaptureResult::frame;
}
}
