// Fuse exact 2x2 BGRA area reduction, red contrast and candidate mask.
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <intrin.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include "pair_peaks.hpp"

namespace {
using Byte = std::uint8_t;
struct View {
  Py_buffer v{};
  ~View() { if (v.obj) PyBuffer_Release(&v); }
};

// Four BGRA pixels -> two pixels of horizontal channel sums.
inline __m128i pairs(const Byte* p) {
  const auto order = _mm_setr_epi8(0,4,1,5,2,6,3,7,8,12,9,13,10,14,11,15);
  return _mm_maddubs_epi16(_mm_shuffle_epi8(_mm_loadu_si128(
      reinterpret_cast<const __m128i*>(p)), order), _mm_set1_epi8(1));
}
inline __m128i area(const Byte* a, const Byte* b) {
  return _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(pairs(a),pairs(b)),
                                       _mm_set1_epi16(2)),2);
}
inline void store4(Byte* p, __m128i v) {
  const int value = _mm_cvtsi128_si32(v);
  std::memcpy(p, &value, sizeof(value));
}

void row(const Byte* a, const Byte* b, Py_ssize_t width, Byte* blue, Byte* red, Byte* mask) {
  Py_ssize_t x = 0;
  const auto select = _mm_setr_epi8(0,4,8,12,1,5,9,13,2,6,10,14,3,7,11,15);
  for (; x+4 <= width; x+=4, a+=32, b+=32) {
    const auto pixels = _mm_packus_epi16(area(a,b),area(a+16,b+16));
    const auto channels = _mm_shuffle_epi8(pixels,select);
    const auto green = _mm_srli_si128(channels,4);
    const auto r = _mm_srli_si128(channels,8);
    const auto contrast = _mm_subs_epu8(r,_mm_max_epu8(channels,green));
    // Both comparisons use unsigned saturation; r >= 128 has its sign bit set.
    const auto outside = _mm_or_si128(_mm_subs_epu8(_mm_set1_epi8(55),contrast),
                                      _mm_subs_epu8(contrast,_mm_set1_epi8(190-256)));
    const auto zero = _mm_setzero_si128();
    store4(blue+x,channels);
    store4(red+x,contrast);
    store4(mask+x,_mm_and_si128(_mm_cmpeq_epi8(outside,zero),_mm_cmpgt_epi8(zero,r)));
  }
  for (; x<width; ++x, a+=8, b+=8) {
    const auto avg = [&](int i) { return (a[i]+a[i+4]+b[i]+b[i+4]+2)/4; };
    const int r = avg(2), c = std::max(0,r-std::max(avg(0),avg(1)));
    blue[x] = Byte(avg(0)); red[x] = Byte(c);
    mask[x] = c>=55 && c<=190 && r>=128 ? 255 : 0;
  }
}

PyObject* reduce(PyObject*, PyObject* args) {
  PyObject *image, *planes;
  if (!PyArg_ParseTuple(args,"OO",&image,&planes)) return nullptr;
  View input,output;
  if (PyObject_GetBuffer(image,&input.v,PyBUF_STRIDES) ||
      PyObject_GetBuffer(planes,&output.v,PyBUF_C_CONTIGUOUS | PyBUF_WRITABLE)) return nullptr;
  const auto& src = input.v;
  const auto& dst = output.v;
  if (src.ndim!=3 || src.itemsize!=1 || src.shape[2]!=4 || src.strides[2]!=1 ||
      src.strides[1]!=4 || src.shape[0]%2 || src.shape[1]%2 || dst.ndim!=3 ||
      dst.itemsize!=1 || dst.shape[0]!=3 || dst.shape[1]!=src.shape[0]/2 ||
      dst.shape[2]!=src.shape[1]/2) {
    PyErr_SetString(PyExc_ValueError,"Expected even BGRA and three contiguous half-size byte planes");
    return nullptr;
  }
  const auto width=dst.shape[2], height=dst.shape[1], span=width*height;
  for (Py_ssize_t y=0; y<height; ++y) {
    const auto* a = static_cast<const Byte*>(src.buf)+2*y*src.strides[0];
    auto* out = static_cast<Byte*>(dst.buf)+y*width;
    row(a,a+src.strides[0],width,out,out+span,out+2*span);
  }
  Py_RETURN_NONE;
}
// Interpolate at (x+.5,y+.5) with one rounding after summing all four
// neighbours, and drop alpha while the channels are still in registers.
PyObject* half_pixel(PyObject*, PyObject* args) {
  PyObject *image, *patch;
  if (!PyArg_ParseTuple(args,"OO",&image,&patch)) return nullptr;
  View input,output;
  if (PyObject_GetBuffer(image,&input.v,PyBUF_STRIDES) ||
      PyObject_GetBuffer(patch,&output.v,PyBUF_C_CONTIGUOUS | PyBUF_WRITABLE)) return nullptr;
  const auto& src = input.v;
  const auto& dst = output.v;
  if (src.ndim!=3 || src.itemsize!=1 || src.shape[2]!=4 || src.strides[2]!=1 ||
      src.strides[1]!=4 || dst.ndim!=3 || dst.itemsize!=1 || dst.shape[2]!=3 ||
      dst.shape[1]!=src.shape[1]-1 || dst.shape[0]!=src.shape[0]-1) {
    PyErr_SetString(PyExc_ValueError,"Expected BGRA with one extra row and column around BGR output");
    return nullptr;
  }
  const auto order = _mm_setr_epi8(0,1,2,4,5,6,8,9,10,12,13,14,-1,-1,-1,-1);
  const auto zero = _mm_setzero_si128();
  auto* out = static_cast<Byte*>(dst.buf);
  for (Py_ssize_t y=0; y<dst.shape[0]; ++y) {
    auto* a = static_cast<const Byte*>(src.buf)+y*src.strides[0];
    auto* b = a+src.strides[0];
    Py_ssize_t x = 0;
    for (; x+4<=dst.shape[1]; x+=4,a+=16,b+=16,out+=12) {
      const auto load = [](const Byte* p) { return _mm_loadu_si128(reinterpret_cast<const __m128i*>(p)); };
      const auto p = load(a), q = load(a+4), r = load(b), s = load(b+4);
      const auto lo = _mm_add_epi16(_mm_add_epi16(_mm_unpacklo_epi8(p,zero),_mm_unpacklo_epi8(q,zero)),
                                    _mm_add_epi16(_mm_unpacklo_epi8(r,zero),_mm_unpacklo_epi8(s,zero)));
      const auto hi = _mm_add_epi16(_mm_add_epi16(_mm_unpackhi_epi8(p,zero),_mm_unpackhi_epi8(q,zero)),
                                    _mm_add_epi16(_mm_unpackhi_epi8(r,zero),_mm_unpackhi_epi8(s,zero)));
      const auto avg = [](__m128i v) { return _mm_srli_epi16(_mm_add_epi16(v,_mm_set1_epi16(2)),2); };
      const auto bgr = _mm_shuffle_epi8(_mm_packus_epi16(avg(lo),avg(hi)),order);
      std::memcpy(out,&bgr,12);
    }
    for (; x<dst.shape[1]; ++x,a+=4,b+=4)
      for (int c=0; c<3; ++c) *out++ = Byte((a[c]+a[c+4]+b[c]+b[c+4]+2)/4);
  }
  Py_RETURN_NONE;
}
const Byte* square(PyObject* list, int i, int side, View& view) {
  if (PyObject_GetBuffer(PyList_GET_ITEM(list,i), &view.v, PyBUF_C_CONTIGUOUS)) return nullptr;
  const auto& v = view.v;
  if (v.ndim != 2 || v.itemsize != 1 || v.shape[0] != side || v.shape[1] != side) {
    PyErr_Format(PyExc_ValueError, "Expected a contiguous %dx%d byte image", side, side);
    return nullptr;
  }
  return static_cast<const Byte*>(v.buf);
}

PyObject* red_peaks(PyObject*, PyObject* args) {
  PyObject *patches, *templates;
  if (!PyArg_ParseTuple(args,"O!O!", &PyList_Type,&patches, &PyList_Type,&templates)) return nullptr;
  constexpr int scales = sizeof(peaks::sizes)/sizeof(peaks::sizes[0]);
  const auto count = PyList_GET_SIZE(patches);
  if (PyList_GET_SIZE(templates)!=scales || count>16) {
    PyErr_SetString(PyExc_ValueError,"Expected five templates and at most 16 proposals");
    return nullptr;
  }
  static const bool supported = peaks::available();
  if (!supported) Py_RETURN_NONE;
  peaks::Template bank[scales];
  for (int i=0; i<scales; ++i) {
    View view;
    const auto* pixels = square(templates,i,peaks::sizes[i],view);
    if (!pixels) return nullptr;
    bank[i].prepare(pixels,peaks::sizes[i]);
    if (bank[i].variance <= 0) Py_RETURN_NONE;
  }
  peaks::Peak results[16];
  for (int i=0; i<count; ++i) {
    View view;
    const auto* pixels = square(patches,i,peaks::width,view);
    if (!pixels) return nullptr;
    results[i] = peaks::search(peaks::Patch(pixels),bank);
    if (results[i].ambiguous()) Py_RETURN_NONE;
  }
  auto* out = PyList_New(count);
  if (!out) return nullptr;
  for (int i=0; i<count; ++i) {
    const auto& r = results[i];
    auto* item = Py_BuildValue("(diii)",r.best,r.x,r.y,r.size);
    if (!item) { Py_DECREF(out); return nullptr; }
    PyList_SET_ITEM(out,i,item);
  }
  return out;
}

PyMethodDef methods[] = {
  {"red_peaks",red_peaks,METH_VARARGS,"Find normalized red matches or request OpenCV fallback."},
  {"reduce",reduce,METH_VARARGS,"Fill blue, red contrast and mask planes."},
  {"half_pixel",half_pixel,METH_VARARGS,"Sample BGRA half a pixel down and right as BGR."},
  {}
};
PyModuleDef module = {PyModuleDef_HEAD_INIT,"_pair_pixels",nullptr,-1,methods};
}
PyMODINIT_FUNC PyInit__pair_pixels() {
  int cpu[4];
  __cpuid(cpu,1);
  if (!(cpu[2] & (1<<9))) {
    PyErr_SetString(PyExc_ImportError,"SSSE3 unavailable");
    return nullptr;
  }
  return PyModule_Create(&module);
}
