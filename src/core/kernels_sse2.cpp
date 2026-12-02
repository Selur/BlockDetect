// SPDX-License-Identifier: GPL-3.0-only
#include <emmintrin.h>

#include <cstring>

#include "kernels_impl.hpp"

namespace bd {
namespace {

struct SSE2 {
  static constexpr int N = 4;
  using F = __m128;
  static F load(const uint8_t* p) {
    int v;
    std::memcpy(&v, p, 4);
    const __m128i z = _mm_setzero_si128();
    return _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(v), z), z));
  }
  static F load(const uint16_t* p) {
    return _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p)), _mm_setzero_si128()));
  }
  static F load(const float* p) { return _mm_loadu_ps(p); }
  static F loadf(const float* p) { return _mm_loadu_ps(p); }
  static void store(float* p, F v) { _mm_storeu_ps(p, v); }
  static F set1(float v) { return _mm_set1_ps(v); }
  static F add(F a, F b) { return _mm_add_ps(a, b); }
  static F div(F a, F b) { return _mm_div_ps(a, b); }
  static F absdiff(F a, F b) { return _mm_andnot_ps(_mm_set1_ps(-0.0f), _mm_sub_ps(a, b)); }
  static F positive(F a) { return _mm_cmpgt_ps(a, _mm_setzero_ps()); }
  static F select(F m, F a, F b) { return _mm_or_ps(_mm_and_ps(m, a), _mm_andnot_ps(m, b)); }
};

}  // namespace

const KernelTable& kernelsSSE2() { return impl::table<SSE2>(); }

}  // namespace bd
