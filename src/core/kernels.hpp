// SPDX-License-Identifier: GPL-3.0-only
// Gradient kernels of the activity-normalised measure; every instruction set gives the same bits as the C kernels.
#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__x86_64__) || defined(_M_X64)
#define BD_X86 1
#elif defined(__aarch64__) || defined(_M_ARM64)
#define BD_NEON 1
#endif

namespace bd {

enum class Isa { C, SSE2, AVX2, AVX512, NEON };

// acc[x] += |s[x] - s[x+1]| / activity(x) for x in [3, w - 4); row holds one image row.
template <typename T>
using HAccFn = void (*)(const T* row, int w, float* acc, float range);
// out[x] = |s(y, x) - s(y+1, x)| / activity(y, x) for x in [1, w); row points to row y, stride in elements.
template <typename T>
using VRowFn = void (*)(const T* row, ptrdiff_t stride, int w, float* out, float range);

struct KernelTable {
  HAccFn<uint8_t> hacc8;
  HAccFn<uint16_t> hacc16;
  HAccFn<float> haccf;
  VRowFn<uint8_t> vrow8;
  VRowFn<uint16_t> vrow16;
  VRowFn<float> vrowf;

  template <typename T>
  HAccFn<T> hacc() const;
  template <typename T>
  VRowFn<T> vrow() const;
};

template <>
inline HAccFn<uint8_t> KernelTable::hacc<uint8_t>() const { return hacc8; }
template <>
inline HAccFn<uint16_t> KernelTable::hacc<uint16_t>() const { return hacc16; }
template <>
inline HAccFn<float> KernelTable::hacc<float>() const { return haccf; }
template <>
inline VRowFn<uint8_t> KernelTable::vrow<uint8_t>() const { return vrow8; }
template <>
inline VRowFn<uint16_t> KernelTable::vrow<uint16_t>() const { return vrow16; }
template <>
inline VRowFn<float> KernelTable::vrow<float>() const { return vrowf; }

const KernelTable& kernelsC();
#if defined(BD_X86)
const KernelTable& kernelsSSE2();
const KernelTable& kernelsAVX2();
const KernelTable& kernelsAVX512();
#elif defined(BD_NEON)
const KernelTable& kernelsNEON();
#endif

// The kernels for opt (-1 = best available, 0 C, 1 SSE2, 2 AVX2, 3 AVX-512, 4 NEON); false if the CPU lacks it.
bool selectKernels(int opt, const KernelTable** table, Isa* isa);

}  // namespace bd
