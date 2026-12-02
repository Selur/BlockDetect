// SPDX-License-Identifier: GPL-3.0-only
// Blockiness of one plane: column and row profiles of a gradient measure, searched for a periodic grid.
#pragma once

#include <cstddef>

#include "kernels.hpp"
#include "params.hpp"

namespace bd {

struct PlaneFormat {
  int width = 0, height = 0;
  int bits = 8;     // 8..16 integer, 32 float
  bool fp = false;
};

// Best grid of one direction: period 0 if no period gives a ratio.
struct Direction {
  float ratio = 0.0f;
  int period = 0;
  int offset = 0;
  float contrast = 0.0f;  // ratio at the offset over the median ratio of the other offsets of the period
};

struct PlaneResult {
  float blockiness = 0.0f;  // the larger ratio of both directions
  Direction h, v;           // h: vertical block edges (columns), v: horizontal block edges (rows)
};

class Engine {
 public:
  Engine(const Params& p, const PlaneFormat& f, const KernelTable& k);
  PlaneResult process(const void* src, ptrdiff_t stride_bytes) const;

 private:
  template <typename T>
  PlaneResult run(const T* src, ptrdiff_t stride) const;

  Params p_;
  PlaneFormat f_;
  const KernelTable& k_;
  float range_;
  double flat_;
};

}  // namespace bd
