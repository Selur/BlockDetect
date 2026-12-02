// SPDX-License-Identifier: GPL-3.0-only
// Runtime instruction set selection.
#include "kernels.hpp"

#if defined(BD_X86)
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

namespace bd {

#if defined(BD_X86)
namespace {

void cpuid(int leaf, int sub, unsigned r[4]) {
#if defined(_MSC_VER)
  int t[4];
  __cpuidex(t, leaf, sub);
  for (int i = 0; i < 4; i++) r[i] = unsigned(t[i]);
#else
  __cpuid_count(leaf, sub, r[0], r[1], r[2], r[3]);
#endif
}

unsigned long long xgetbv0() {
#if defined(_MSC_VER)
  return _xgetbv(0);
#else
  unsigned lo, hi;
  __asm__ volatile("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
  return (static_cast<unsigned long long>(hi) << 32) | lo;
#endif
}

struct Features {
  bool avx2 = false, avx512 = false;
};

Features detect() {
  Features f;
  unsigned r[4];
  cpuid(0, 0, r);
  const unsigned max_leaf = r[0];
  cpuid(1, 0, r);
  const bool osxsave = (r[2] >> 27) & 1, avx = (r[2] >> 28) & 1;
  const unsigned long long xcr0 = osxsave ? xgetbv0() : 0;
  const bool ymm = avx && (xcr0 & 0x06) == 0x06;   // OS saves XMM and YMM state
  const bool zmm = ymm && (xcr0 & 0xE0) == 0xE0;   // and opmask and ZMM state
  if (max_leaf >= 7) {
    cpuid(7, 0, r);
    f.avx2 = ymm && ((r[1] >> 5) & 1);
    f.avx512 = zmm && ((r[1] >> 16) & 1);
  }
  return f;
}

}  // namespace
#endif

bool selectKernels(int opt, const KernelTable** table, Isa* isa) {
  if (opt == 0) {
    *table = &kernelsC();
    *isa = Isa::C;
    return true;
  }
#if defined(BD_X86)
  static const Features f = detect();
  if (opt == -1) opt = f.avx512 ? 3 : (f.avx2 ? 2 : 1);
  switch (opt) {
    case 1:
      *table = &kernelsSSE2();
      *isa = Isa::SSE2;
      return true;
    case 2:
      *table = &kernelsAVX2();
      *isa = Isa::AVX2;
      return f.avx2;
    case 3:
      *table = &kernelsAVX512();
      *isa = Isa::AVX512;
      return f.avx512;
    default:
      return false;
  }
#elif defined(BD_NEON)
  if (opt == -1 || opt == 4) {  // NEON is part of the AArch64 base set
    *table = &kernelsNEON();
    *isa = Isa::NEON;
    return true;
  }
  return false;
#else
  if (opt == -1) {
    *table = &kernelsC();
    *isa = Isa::C;
    return true;
  }
  return false;
#endif
}

}  // namespace bd
