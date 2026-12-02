// SPDX-License-Identifier: GPL-3.0-only
// Gradient kernels as one template over vector traits V (N lanes of float). Integer samples are converted to float
// before any arithmetic: differences and activity sums of integers stay exact, so the order of the six activity terms
// (that of the C reference) only matters for float input, and every tier gives the same bits.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "kernels.hpp"

namespace bd {
namespace impl {

// The reference per sample: |s0 - s1| over the summed neighbour activity, or over range where there is none.
template <typename T>
inline float gradientC(const T* s, ptrdiff_t step, float range) {
  auto at = [&](int k) { return float(s[k * step]); };
  const float d0 = std::fabs(at(0) - at(1));
  float temp = 0.0f;
  temp += std::fabs(at(1) - at(2));
  temp += std::fabs(at(2) - at(3));
  temp += std::fabs(at(3) - at(4));
  temp += std::fabs(at(0) - at(-1));
  temp += std::fabs(at(-1) - at(-2));
  temp += std::fabs(at(-2) - at(-3));
  return temp > 0.0f ? d0 / temp : d0 / range;
}

template <class V, typename T>
inline typename V::F gradientV(const T* s, ptrdiff_t step, typename V::F range) {
  auto at = [&](int k) { return V::load(s + k * step); };
  const auto d0 = V::absdiff(at(0), at(1));
  auto temp = V::absdiff(at(1), at(2));
  temp = V::add(temp, V::absdiff(at(2), at(3)));
  temp = V::add(temp, V::absdiff(at(3), at(4)));
  temp = V::add(temp, V::absdiff(at(0), at(-1)));
  temp = V::add(temp, V::absdiff(at(-1), at(-2)));
  temp = V::add(temp, V::absdiff(at(-2), at(-3)));
  return V::select(V::positive(temp), V::div(d0, temp), V::div(d0, range));
}

template <class V, typename T>
void hacc(const T* row, int w, float* acc, float range) {
  int x = 3;
  const int end = w - 4;
  if constexpr (V::N > 1) {
    const auto r = V::set1(range);
    for (; x + V::N <= end; x += V::N) V::store(acc + x, V::add(V::loadf(acc + x), gradientV<V>(row + x, 1, r)));
  }
  for (; x < end; x++) acc[x] += gradientC(row + x, 1, range);
}

template <class V, typename T>
void vrow(const T* row, ptrdiff_t stride, int w, float* out, float range) {
  int x = 1;
  if constexpr (V::N > 1) {
    const auto r = V::set1(range);
    for (; x + V::N <= w; x += V::N) V::store(out + x, gradientV<V>(row + x, stride, r));
  }
  for (; x < w; x++) out[x] = gradientC(row + x, stride, range);
}

// One lane: the C kernels.
struct Scalar {
  static constexpr int N = 1;
  using F = float;
};

template <class V>
const KernelTable& table() {
  static const KernelTable t = {hacc<V, uint8_t>, hacc<V, uint16_t>, hacc<V, float>,
                                vrow<V, uint8_t>, vrow<V, uint16_t>, vrow<V, float>};
  return t;
}

}  // namespace impl
}  // namespace bd
