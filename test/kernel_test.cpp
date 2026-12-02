// SPDX-License-Identifier: GPL-3.0-only
// Every instruction set of this CPU against the C kernels on random data: the outputs must be bit-identical.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <type_traits>
#include <vector>

#include "core/kernels.hpp"

using namespace bd;

namespace {

std::mt19937 rng(12345);

template <typename T>
std::vector<T> randomPlane(int w, int h, int bits, int flat_every) {
  std::vector<T> v(size_t(w) * size_t(h));
  std::uniform_int_distribution<int> pick(0, (1 << (bits < 32 ? bits : 8)) - 1);
  std::uniform_real_distribution<float> fpick(-0.5f, 1.0f);
  for (size_t i = 0; i < v.size(); i++) {
    if (flat_every && i % size_t(flat_every) < 5 && i > 0) {
      v[i] = v[i - 1];  // runs of equal samples: no activity around them
      continue;
    }
    if constexpr (std::is_same_v<T, float>)
      v[i] = fpick(rng);
    else
      v[i] = T(pick(rng));
  }
  return v;
}

template <typename T>
int compare(const KernelTable& ref, const KernelTable& k, const char* name, int bits) {
  int bad = 0;
  const int widths[] = {1, 7, 8, 9, 13, 31, 33, 64, 67, 720, 1921};
  const float range = std::is_same_v<T, float> ? 1.0f : float(1 << bits);
  for (int w : widths)
    for (int flat : {0, 9}) {
      const int h = 12;
      const auto plane = randomPlane<T>(w, h, bits, flat);
      std::vector<float> a(size_t(w) + 1, 0.0f), b(size_t(w) + 1, 0.0f);
      if (w > 7)
        for (int y = 1; y < h; y++) {
          ref.hacc<T>()(plane.data() + y * w, w, a.data(), range);
          k.hacc<T>()(plane.data() + y * w, w, b.data(), range);
        }
      if (std::memcmp(a.data(), b.data(), a.size() * sizeof(float))) {
        std::printf("FAIL %s hacc bits=%d w=%d flat=%d\n", name, bits, w, flat);
        bad++;
      }
      for (int y = 3; y < h - 4; y++) {
        std::fill(a.begin(), a.end(), 0.0f);
        std::fill(b.begin(), b.end(), 0.0f);
        ref.vrow<T>()(plane.data() + y * w, w, w, a.data(), range);
        k.vrow<T>()(plane.data() + y * w, w, w, b.data(), range);
        if (std::memcmp(a.data(), b.data(), a.size() * sizeof(float))) {
          std::printf("FAIL %s vrow bits=%d w=%d y=%d flat=%d\n", name, bits, w, y, flat);
          bad++;
        }
      }
    }
  return bad;
}

}  // namespace

int main() {
  const KernelTable& ref = kernelsC();
  int bad = 0, tested = 0;
  for (int opt = 1; opt <= 4; opt++) {
    const KernelTable* k = nullptr;
    Isa isa;
    if (!selectKernels(opt, &k, &isa)) {
      std::printf("opt=%d not available on this CPU\n", opt);
      continue;
    }
    static const char* const names[5] = {"C", "SSE2", "AVX2", "AVX-512", "NEON"};
    const char* name = names[opt];
    bad += compare<uint8_t>(ref, *k, name, 8);
    for (int bits : {10, 12, 16}) bad += compare<uint16_t>(ref, *k, name, bits);
    bad += compare<float>(ref, *k, name, 32);
    tested++;
    std::printf("%s checked\n", name);
  }
  std::printf("%d tier(s), %d failure(s)\n", tested, bad);
  return bad ? 1 : 0;
}
