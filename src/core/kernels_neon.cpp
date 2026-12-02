// SPDX-License-Identifier: GPL-3.0-only
// AArch64 NEON (part of the base instruction set). Loads read exactly the lanes they use: 4 bytes or 4 words.
#include <arm_neon.h>

#include <cstring>

#include "kernels_impl.hpp"

namespace bd {
namespace {

struct NEON {
  static constexpr int N = 4;
  using F = float32x4_t;
  using M = uint32x4_t;
  static F load(const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    const uint16x8_t w = vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(v)));
    return vcvtq_f32_u32(vmovl_u16(vget_low_u16(w)));
  }
  static F load(const uint16_t* p) { return vcvtq_f32_u32(vmovl_u16(vld1_u16(p))); }
  static F load(const float* p) { return vld1q_f32(p); }
  static F loadf(const float* p) { return vld1q_f32(p); }
  static void store(float* p, F v) { vst1q_f32(p, v); }
  static F set1(float v) { return vdupq_n_f32(v); }
  static F add(F a, F b) { return vaddq_f32(a, b); }
  static F div(F a, F b) { return vdivq_f32(a, b); }
  static F absdiff(F a, F b) { return vabsq_f32(vsubq_f32(a, b)); }
  static M positive(F a) { return vcgtq_f32(a, vdupq_n_f32(0.0f)); }
  static F select(M m, F a, F b) { return vbslq_f32(m, a, b); }
};

}  // namespace

const KernelTable& kernelsNEON() { return impl::table<NEON>(); }

}  // namespace bd
