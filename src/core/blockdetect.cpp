// SPDX-License-Identifier: GPL-3.0-only
// Mode 0 follows FFmpeg's blockdetect (Muijs and Kirenko, EUSIPCO 2005) per frame, with the loop bounds, the max of
// three neighbours at border positions and the float summation order of the AviSynth+ port, so that offset 0 gives
// its exact values. Mode 1 measures steps in flat areas: the step across a border where both sides are flat, against
// the same step half a period inside the blocks.
#include "blockdetect.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bd {

namespace {

// Median ratio of the other offsets of a period.
float medianOfOthers(const std::vector<float>& row, int skip) {
  std::vector<float> o;
  o.reserve(row.size());
  for (size_t k = 0; k < row.size(); k++)
    if (int(k) != skip) o.push_back(row[k]);
  if (o.empty()) return 0.0f;
  std::sort(o.begin(), o.end());
  const size_t n = o.size();
  return n % 2 ? o[n / 2] : float((double(o[n / 2 - 1]) + double(o[n / 2])) / 2.0);
}

// Best period and offset of one direction from its per-offset ratios.
struct Search {
  const Params& p;
  Direction best;

  template <class RatioFn>
  void run(RatioFn ratio) {
    for (int period = p.period_min; period <= p.period_max; period++) {
      const int offsets = p.offsets ? period : 1;
      std::vector<float> row(size_t(offsets), 0.0f);
      int top = -1;
      for (int o = 0; o < offsets; o++) {
        row[size_t(o)] = ratio(period, o);
        if (row[size_t(o)] > best.ratio && (top < 0 || row[size_t(o)] > row[size_t(top)])) top = o;
      }
      if (top < 0) continue;
      best.ratio = row[size_t(top)];
      best.period = period;
      best.offset = top;
      if (p.offsets) {
        const float med = medianOfOthers(row, top);
        best.contrast = med > 0.0f ? best.ratio / med : 0.0f;
      }
    }
  }
};

// Mode 0: s holds the accumulated gradient per position, valid in [lo, hi) with zeros at lo - 1 and hi.
Direction searchGradient(const Params& p, const std::vector<float>& s, int lo, int hi) {
  Search search{p, {}};
  if (hi <= lo) return search.best;
  search.run([&](int period, int o) {
    float block = 0.0f, nonblock = 0.0f;
    int block_count = 0, nonblock_count = 0;
    for (int x = lo; x < hi; x++) {
      if ((x + o) % period == period - 1) {
        block += std::max(std::max(s[size_t(x)], s[size_t(x) + 1]), s[size_t(x) - 1]);
        block_count++;
      } else {
        nonblock += s[size_t(x)];
        nonblock_count++;
      }
    }
    if (block_count && nonblock_count && nonblock) return (block / block_count) / (nonblock / nonblock_count);
    return 0.0f;
  });
  return search.best;
}

// Mode 1: summed steps and their counts per position in [lo, hi); border class x % p == p - 1 - o, inner class half
// a period before it. min_count: a class with fewer flat samples gives no ratio. eps: smallest inner mean step.
Direction searchFlat(const Params& p, const std::vector<double>& val, const std::vector<int64_t>& cnt, int lo, int hi,
                     double min_count, double eps) {
  Search search{p, {}};
  if (hi <= lo) return search.best;
  std::vector<double> sv;
  std::vector<int64_t> sc;
  int cached = 0;
  search.run([&](int period, int o) {
    if (cached != period) {
      sv.assign(size_t(period), 0.0);
      sc.assign(size_t(period), 0);
      for (int x = lo; x < hi; x++) {
        sv[size_t(x % period)] += val[size_t(x)];
        sc[size_t(x % period)] += cnt[size_t(x)];
      }
      cached = period;
    }
    const int rb = ((period - 1 - o) % period + period) % period;
    const int ri = ((rb - period / 2) % period + period) % period;
    if (double(sc[size_t(rb)]) < min_count || double(sc[size_t(ri)]) < min_count) return 0.0f;
    const double inner = std::max(sv[size_t(ri)] / double(sc[size_t(ri)]), eps);
    return float((sv[size_t(rb)] / double(sc[size_t(rb)])) / inner);
  });
  return search.best;
}

}  // namespace

Engine::Engine(const Params& p, const PlaneFormat& f, const KernelTable& k) : p_(p), f_(f), k_(k) {
  range_ = f.fp ? 1.0f : float(1 << f.bits);
  flat_ = f.fp ? p.flat / 255.0 : p.flat * double(1 << (f.bits - 8));
}

PlaneResult Engine::process(const void* src, ptrdiff_t stride_bytes) const {
  if (f_.fp) return run(static_cast<const float*>(src), stride_bytes / ptrdiff_t(sizeof(float)));
  if (f_.bits == 8) return run(static_cast<const uint8_t*>(src), stride_bytes);
  return run(static_cast<const uint16_t*>(src), stride_bytes / ptrdiff_t(sizeof(uint16_t)));
}

template <typename T>
PlaneResult Engine::run(const T* src, ptrdiff_t stride) const {
  const int w = f_.width, h = f_.height;
  PlaneResult r;
  if (p_.mode == 0) {
    std::vector<float> cols(size_t(w) + 1, 0.0f), rows(size_t(h) + 1, 0.0f);
    if (w > 7)
      for (int y = 1; y < h; y++) k_.hacc<T>()(src + y * stride, w, cols.data(), range_);
    if (h > 7) {
      std::vector<float> line(size_t(w), 0.0f);
      for (int y = 3; y < h - 4; y++) {
        k_.vrow<T>()(src + y * stride, stride, w, line.data(), range_);
        float sum = 0.0f;
        for (int x = 1; x < w; x++) sum += line[size_t(x)];
        rows[size_t(y)] = sum;
      }
    }
    r.h = searchGradient(p_, cols, 3, w - 4);
    r.v = searchGradient(p_, rows, 3, h - 4);
  } else {
    const double flat = flat_;
    std::vector<double> cv(size_t(w), 0.0), rv(size_t(h), 0.0);
    std::vector<int64_t> cc(size_t(w), 0), rc(size_t(h), 0);
    auto d = [](T a, T b) { return std::fabs(double(a) - double(b)); };
    for (int y = 0; y < h; y++) {
      const T* s = src + y * stride;
      for (int x = 1; x < w - 2; x++)
        if (d(s[x], s[x - 1]) < flat && d(s[x + 2], s[x + 1]) < flat) {
          cv[size_t(x)] += d(s[x + 1], s[x]);
          cc[size_t(x)]++;
        }
    }
    for (int y = 1; y < h - 2; y++) {
      const T* up = src + (y - 1) * stride;
      const T* s = src + y * stride;
      const T* dn = src + (y + 1) * stride;
      const T* dn2 = src + (y + 2) * stride;
      for (int x = 0; x < w; x++)
        if (d(s[x], up[x]) < flat && d(dn2[x], dn[x]) < flat) {
          rv[size_t(y)] += d(dn[x], s[x]);
          rc[size_t(y)]++;
        }
    }
    const double min_count = 1e-4 * double(w) * double(h);
    const double eps = 1e-6 * (f_.fp ? 1.0 : double((1 << f_.bits) - 1));
    r.h = searchFlat(p_, cv, cc, 1, w - 2, min_count, eps);
    r.v = searchFlat(p_, rv, rc, 1, h - 2, min_count, eps);
  }
  r.blockiness = std::max(r.h.ratio, r.v.ratio);
  return r;
}

}  // namespace bd
