// SPDX-License-Identifier: GPL-3.0-only
#include <immintrin.h>

#include "kernels_impl.hpp"

namespace bd {
namespace {

struct AVX2 {
  static constexpr int N = 8;
  using F = __m256;
  static F load(const uint8_t* p) {
    return _mm256_cvtepi32_ps(_mm256_cvtepu8_epi32(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p))));
  }
  static F load(const uint16_t* p) {
    return _mm256_cvtepi32_ps(_mm256_cvtepu16_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p))));
  }
  static F load(const float* p) { return _mm256_loadu_ps(p); }
  static F loadf(const float* p) { return _mm256_loadu_ps(p); }
  static void store(float* p, F v) { _mm256_storeu_ps(p, v); }
  static F set1(float v) { return _mm256_set1_ps(v); }
  static F add(F a, F b) { return _mm256_add_ps(a, b); }
  static F div(F a, F b) { return _mm256_div_ps(a, b); }
  static F absdiff(F a, F b) { return _mm256_andnot_ps(_mm256_set1_ps(-0.0f), _mm256_sub_ps(a, b)); }
  static F positive(F a) { return _mm256_cmp_ps(a, _mm256_setzero_ps(), _CMP_GT_OQ); }
  static F select(F m, F a, F b) { return _mm256_blendv_ps(b, a, m); }
};

}  // namespace

const KernelTable& kernelsAVX2() { return impl::table<AVX2>(); }

}  // namespace bd
