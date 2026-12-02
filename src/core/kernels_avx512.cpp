// SPDX-License-Identifier: GPL-3.0-only
// AVX-512F only (no BW/DQ): unsigned widening loads, abs and masked blends are all part of the foundation set.
#include <immintrin.h>

#include "kernels_impl.hpp"

namespace bd {
namespace {

struct AVX512 {
  static constexpr int N = 16;
  using F = __m512;
  struct M {
    __mmask16 k;
  };
  static F load(const uint8_t* p) {
    return _mm512_cvtepi32_ps(_mm512_cvtepu8_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p))));
  }
  static F load(const uint16_t* p) {
    return _mm512_cvtepi32_ps(_mm512_cvtepu16_epi32(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p))));
  }
  static F load(const float* p) { return _mm512_loadu_ps(p); }
  static F loadf(const float* p) { return _mm512_loadu_ps(p); }
  static void store(float* p, F v) { _mm512_storeu_ps(p, v); }
  static F set1(float v) { return _mm512_set1_ps(v); }
  static F add(F a, F b) { return _mm512_add_ps(a, b); }
  static F div(F a, F b) { return _mm512_div_ps(a, b); }
  static F absdiff(F a, F b) { return _mm512_abs_ps(_mm512_sub_ps(a, b)); }
  static M positive(F a) { return {_mm512_cmp_ps_mask(a, _mm512_setzero_ps(), _CMP_GT_OQ)}; }
  static F select(M m, F a, F b) { return _mm512_mask_blend_ps(m.k, b, a); }
};

}  // namespace

const KernelTable& kernelsAVX512() { return impl::table<AVX512>(); }

}  // namespace bd
