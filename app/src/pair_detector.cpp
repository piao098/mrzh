#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "pair_detector.hpp"
#include <chrono>
#include <filesystem>
#include <stdexcept>
#include <windows.h>
#include <vector>

namespace mrzh {
namespace {
// On hybrid CPUs an unfocused detector can land on an efficiency core.
// Restrict just this call, preserving caller affinity and process limits.
DWORD_PTR performance_cores() {
  if (GetActiveProcessorGroupCount() != 1) return 0;
  DWORD bytes = 0;
  GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &bytes);
  if (!bytes) return 0;
  std::vector<unsigned char> buffer(bytes);
  if (!GetLogicalProcessorInformationEx(RelationProcessorCore,
          reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()), &bytes)) return 0;
  DWORD_PTR fast = 0, all = 0;
  BYTE highest = 0;
  for (DWORD pos=0; pos<bytes;) {
    const auto* info = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data()+pos);
    const auto& core = info->Processor;
    if (!info->Size || core.GroupCount != 1) return 0;
    if (core.EfficiencyClass > highest) {
      highest = core.EfficiencyClass;
      fast = 0;
    }
    if (core.EfficiencyClass == highest) fast |= core.GroupMask[0].Mask;
    all |= core.GroupMask[0].Mask;
    pos += info->Size;
  }
  return fast == all ? 0 : fast;
}

struct DetectionScope {
  const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  double& elapsed;
  DWORD_PTR previous{};
  explicit DetectionScope(double& ms) : elapsed(ms) {
    static const auto fast = performance_cores();
    GROUP_AFFINITY current{};
    if (fast && GetThreadGroupAffinity(GetCurrentThread(), &current)) {
      const auto allowed = fast & current.Mask;
      if (allowed && allowed != current.Mask)
        previous = SetThreadAffinityMask(GetCurrentThread(), allowed);
    }
  }
  ~DetectionScope() {
    if (previous) SetThreadAffinityMask(GetCurrentThread(), previous);
    elapsed = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  }
};

struct Release { void operator()(PyObject* obj) const { Py_DECREF(obj); } };
using Object = std::unique_ptr<PyObject, Release>;

[[noreturn]] void failure(const char* stage) {
  PyObject *type{}, *value{}, *trace{};
  PyErr_Fetch(&type, &value, &trace);
  Object t(type), v(value), tb(trace), message(value ? PyObject_Str(value) : nullptr);
  const char* detail = message ? PyUnicode_AsUTF8(message.get()) : nullptr;
  throw std::runtime_error(std::string(stage) + ": " + (detail ? detail : "invalid result"));
}
}

struct PairDetector::State {
  Object detect,calibration;
  ~State() {
    calibration.reset();detect.reset();
    if (Py_IsInitialized()) Py_FinalizeEx();
  }
};

PairDetector::PairDetector() : state_(std::make_unique<State>()) {
  const auto root = std::filesystem::current_path();
  const auto python = root / L".venv" / L"Scripts" / L"python.exe";
  PyConfig config;
  PyConfig_InitIsolatedConfig(&config);
  PyStatus status = PyConfig_SetString(&config, &config.program_name, python.c_str());
  if (!PyStatus_Exception(status))
    status = PyConfig_SetString(&config, &config.executable, python.c_str());
  if (!PyStatus_Exception(status)) status = Py_InitializeFromConfig(&config);
  PyConfig_Clear(&config);
  if (PyStatus_Exception(status))
    throw std::runtime_error(status.err_msg ? status.err_msg : "Python initialization failed");
  Object path(PyUnicode_FromWideChar(root.c_str(), -1));
  if (!path || PyList_Insert(PySys_GetObject("path"), 0, path.get()) < 0)
    failure("project path");
  // Find the optional pixel accelerator next to the current executable.
  wchar_t exe[32768];
  const auto length = GetModuleFileNameW(nullptr, exe, 32768);
  if (length && length < 32768) {
    Object dir(PyUnicode_FromWideChar(std::filesystem::path(exe).parent_path().c_str(), -1));
    if (!dir || PyList_Append(PySys_GetObject("path"), dir.get()) < 0)
      failure("pixel module path");
  }
  Object module(PyImport_ImportModule("python_test.skull_pair"));
  if (!module) failure("python_test.skull_pair");
  Object factory(PyObject_GetAttrString(module.get(), "RingTrace"));
  if (!factory) failure("RingTrace");
  state_->detect.reset(PyObject_CallNoArgs(factory.get()));
  if (!state_->detect || !PyCallable_Check(state_->detect.get())) failure("RingTrace()");
}

PairDetector::~PairDetector() = default;
void PairDetector::reset_history() {
  Object result(PyObject_CallMethod(state_->detect.get(), "reset", nullptr));
  if (!result) failure("RingTrace.reset");
}
void PairDetector::calibration_start(const std::string& folder){
  Object module(PyImport_ImportModule("python_test.camera"));
  if(!module)failure("camera module");
  state_->calibration.reset(PyObject_CallMethod(module.get(),"Session","s",folder.c_str()));
  if(!state_->calibration)failure("camera session");
}
void PairDetector::calibration_cancel(){state_->calibration.reset();}
void PairDetector::calibration_sample(const Frame& frame,double ready,double read,const SyncFrame& z){
  auto* pixels=reinterpret_cast<char*>(const_cast<std::uint8_t*>(frame.bgra.data()));
  Object buffer(PyMemoryView_FromMemory(pixels,static_cast<Py_ssize_t>(frame.bgra.size()),PyBUF_READ));
  if(!buffer)failure("camera buffer");
  const double presented=frame.presented_at==std::chrono::steady_clock::time_point{}?-1:
    std::chrono::duration<double,std::milli>(frame.presented_at.time_since_epoch()).count();
  Object result(PyObject_CallMethod(state_->calibration.get(),"sample","OiiddLLLLIdd",buffer.get(),frame.width,frame.height,
    ready,read,z.hand.counts[0],z.hand.counts[1],z.automatic.counts[0],z.automatic.counts[1],z.keys.held|z.keys.pressed,
    std::chrono::duration<double,std::milli>(z.automatic.last_send.time_since_epoch()).count(),presented));
  if(!result)failure("camera sample");
}
std::array<float,8> PairDetector::calibration_finish(){
  Object result(PyObject_CallMethod(state_->calibration.get(),"finish",nullptr));
  calibration_cancel();
  std::array<float,8> v{};
  if(!result || !PyArg_ParseTuple(result.get(),"ffffffff",&v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6],&v[7]))failure("camera fit");
  return v;
}

std::vector<Detection> PairDetector::infer(const Frame& frame, int screen_height,
                                          float red, float blue, double& elapsed_ms, PairFocus focus, PairStats* stats) {
  DetectionScope timing(elapsed_ms);
  if (frame.width <= 0 || frame.height <= 0 || frame.height > screen_height ||
      frame.bgra.size() != static_cast<size_t>(frame.width)*frame.height*4)
    throw std::invalid_argument("Invalid BGRA capture dimensions");
  auto* data = reinterpret_cast<char*>(const_cast<std::uint8_t*>(frame.bgra.data()));
  Object buffer(PyMemoryView_FromMemory(data, static_cast<Py_ssize_t>(frame.bgra.size()), PyBUF_READ));
  if (!buffer) failure("capture buffer");
  Object result(PyObject_CallFunction(state_->detect.get(), "Oiiiddii", buffer.get(),
                                      frame.width, frame.height, screen_height,
                                      static_cast<double>(red), static_cast<double>(blue), focus.width, focus.height));
  PyObject* points{};
  PairStats counts{};
  if (!result || !PyArg_ParseTuple(result.get(),"O!iiiiddiid",&PyList_Type,&points,&counts.red_candidates,
        &counts.blue_searches,&counts.blue_matches,&counts.outside_focus,&counts.red_ms,&counts.blue_ms,
        &counts.arc_side,&counts.arc_rays,&counts.arc_ms)) failure("RingTrace");
  if(stats)*stats=counts;
  std::vector<Detection> detections;
  for (Py_ssize_t i = 0; i < PyList_Size(points); ++i) {
    int x{}, y{};
    float score{};
    BadgeCenters badges{};
    int ring{};
    if (!PyArg_ParseTuple(PyList_GetItem(points, i), "iifiiiiffiip", &x, &y, &score,
                          &badges.red_x, &badges.red_y, &badges.blue_x, &badges.blue_y,
                          &badges.red_score,&badges.blue_score,&badges.red_diameter,&badges.blue_diameter,&ring))
      failure("pair coordinates");
    badges.ring=ring!=0;
    if (x < 0 || x >= frame.width || y < 0 || y >= frame.height) continue;
    // The small square is a point marker, not a measured body box.
    detections.push_back({x-8.f,y-8.f,x+8.f,y+8.f,score,1,badges});
  }
  return detections;
}
}
