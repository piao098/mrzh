#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "pair_detector.hpp"
#include <chrono>
#include <filesystem>
#include <stdexcept>

namespace mrzh {
namespace {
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
  Object detect;
  ~State() {
    detect.reset();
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
  Object module(PyImport_ImportModule("python_test.skull_pair"));
  if (!module) failure("python_test.skull_pair");
  state_->detect.reset(PyObject_GetAttrString(module.get(), "live_points"));
  if (!state_->detect || !PyCallable_Check(state_->detect.get())) failure("live_points");
}

PairDetector::~PairDetector() = default;

std::vector<Detection> PairDetector::infer(const Frame& frame, int screen_height,
                                          float red, float blue, double& elapsed_ms, int focus_size) {
  const auto start = std::chrono::steady_clock::now();
  if (frame.width <= 0 || frame.height <= 0 || frame.height > screen_height ||
      frame.bgra.size() != static_cast<size_t>(frame.width)*frame.height*4)
    throw std::invalid_argument("Invalid BGRA capture dimensions");
  auto* data = reinterpret_cast<char*>(const_cast<std::uint8_t*>(frame.bgra.data()));
  Object buffer(PyMemoryView_FromMemory(data, static_cast<Py_ssize_t>(frame.bgra.size()), PyBUF_READ));
  if (!buffer) failure("capture buffer");
  Object points(PyObject_CallFunction(state_->detect.get(), "Oiiiddi", buffer.get(),
                                      frame.width, frame.height, screen_height,
                                      static_cast<double>(red), static_cast<double>(blue), focus_size));
  if (!points || !PyList_Check(points.get())) failure("live_points");
  std::vector<Detection> detections;
  for (Py_ssize_t i = 0; i < PyList_Size(points.get()); ++i) {
    int x{}, y{};
    float score{};
    BadgeCenters badges{};
    if (!PyArg_ParseTuple(PyList_GetItem(points.get(), i), "iifiiii", &x, &y, &score,
                          &badges.red_x, &badges.red_y, &badges.blue_x, &badges.blue_y))
      failure("pair coordinates");
    if (x < 0 || x >= frame.width || y < 0 || y >= frame.height) continue;
    // The small square is a point marker, not a measured body box.
    detections.push_back({x-8.f,y-8.f,x+8.f,y+8.f,score,1,badges});
  }
  elapsed_ms = std::chrono::duration<double,std::milli>(
      std::chrono::steady_clock::now()-start).count();
  return detections;
}
}
