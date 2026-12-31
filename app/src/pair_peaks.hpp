#pragma once
#include <immintrin.h>
#include <intrin.h>
#include <cmath>
#include <cstdint>
#include <cstring>

// Fixed geometry of the red proposal stage. A row fits in a single AVX
// register. Signed template bytes represent T-128; centering cancels the bias.
namespace peaks {
using Byte = std::uint8_t;
constexpr int width = 42;
constexpr int sizes[] = {22, 24, 26, 28, 30};

inline bool available() {
  int cpu[4];
  __cpuid(cpu, 0);
  if (cpu[0] < 7) return false;
  __cpuid(cpu, 1);
  if (!(cpu[2] & (1<<27)) || !(cpu[2] & (1<<28)) || (_xgetbv(0) & 6) != 6) return false;
  __cpuidex(cpu, 7, 0);
  if (cpu[0] < 1 || !(cpu[1] & (1<<5))) return false;
  __cpuidex(cpu, 7, 1);
  return (cpu[0] & (1<<4)) != 0; // AVX-VNNI, not AVX-512
}

struct Template {
  alignas(32) std::int8_t rows[30][32]{};
  int sum = 0;
  double variance = 0;

  void prepare(const Byte* src, int n) {
    int sq = 0;
    for (int y=0; y<n; ++y) for (int x=0; x<n; ++x) {
      const int t = *src++ - 128;
      rows[y][x] = static_cast<std::int8_t>(t);
      sum += t;
      sq += t*t;
    }
    variance = double(n*n)*sq - double(sum)*sum;
  }
};

struct Patch {
  // Padding permits a 32-byte read even at the rightmost valid origin.
  alignas(32) Byte image[width][64]{};
  struct Stats { int sum, sq; };
  Stats integral[width+1][width+1]{};

  explicit Patch(const Byte* src) {
    for (int y=0; y<width; ++y, src+=width) {
      std::memcpy(image[y], src, width);
      int sum = 0, sq = 0;
      for (int x=0; x<width; ++x) {
        sum += src[x];
        sq += src[x]*src[x];
        const auto prev = integral[y][x+1];
        integral[y+1][x+1] = {prev.sum+sum, prev.sq+sq};
      }
    }
  }
  Stats window(int x, int y, int n) const {
    const auto a=integral[y][x], b=integral[y][x+n];
    const auto c=integral[y+n][x], d=integral[y+n][x+n];
    return {d.sum-b.sum-c.sum+a.sum, d.sq-b.sq-c.sq+a.sq};
  }
};

struct Peak {
  double best = 0, second = 0;
  int x = 0, y = 0, size = 0;
  bool ambiguous() const {
    // Decisions very close to the cutoff or a tie use the original batch:
    // OpenCV's floating cross correlation need not round like integer dots.
    return std::abs(best-.52) < .00005 || (best >= .52 && best-second < .00005);
  }
};

inline int horizontal_sum(__m256i v) {
  auto s = _mm_add_epi32(_mm256_castsi256_si128(v), _mm256_extracti128_si256(v,1));
  s = _mm_add_epi32(s, _mm_srli_si128(s,8));
  return _mm_cvtsi128_si32(_mm_add_epi32(s, _mm_srli_si128(s,4)));
}

// Share one template row load across four adjacent positions. Ignore the
// padded lanes on the last group; the integral image uses only real pixels.
__declspec(noinline) inline Peak search(const Patch& patch, const Template* bank) {
  Peak peak;
  for (const int n : sizes) {
    const Template& t = *bank++;
    const int end = width-n+1;
    const double count = n*n;
    for (int y=0; y<end; ++y) for (int x=0; x<end; x+=4) {
      auto a = _mm256_setzero_si256(), b = a, c = a, d = a;
      for (int k=0; k<n; ++k) {
        const auto tpl = _mm256_load_si256(reinterpret_cast<const __m256i*>(t.rows[k]));
        const auto* p = patch.image[y+k]+x;
        a = _mm256_dpbusd_avx_epi32(a,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p)),tpl);
        b = _mm256_dpbusd_avx_epi32(b,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p+1)),tpl);
        c = _mm256_dpbusd_avx_epi32(c,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p+2)),tpl);
        d = _mm256_dpbusd_avx_epi32(d,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p+3)),tpl);
      }
      const int dots[] = {horizontal_sum(a),horizontal_sum(b),horizontal_sum(c),horizontal_sum(d)};
      for (int j=0; j<4 && x+j<end; ++j) {
        const auto s = patch.window(x+j,y,n);
        const double numerator = count*dots[j] - double(s.sum)*t.sum;
        if (numerator <= 0) continue;
        const double variance = count*s.sq - double(s.sum)*s.sum;
        if (variance <= 0) continue;
        const double score = numerator/std::sqrt(variance*t.variance);
        if (score > peak.best) peak = {score,peak.best,x+j,y,n};
        else if (score > peak.second) peak.second = score;
      }
    }
  }
  return peak;
}
}
