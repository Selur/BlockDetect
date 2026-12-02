// SPDX-License-Identifier: GPL-3.0-only
// Parameters of BlockDetect, shared by the AviSynth+ and VapourSynth interfaces.
#pragma once

#include <stdexcept>
#include <string>
#include <vector>

namespace bd {

// Named argument access of a host.
class Args {
 public:
  virtual ~Args() = default;
  virtual bool has(const char* name) const = 0;
  virtual int i(const char* name, int def) const = 0;
  virtual double f(const char* name, double def) const = 0;
  virtual bool b(const char* name, bool def) const = 0;
  virtual std::vector<int> ints(const char* name) const = 0;
};

struct Params {
  int period_min = 3;
  int period_max = 24;
  std::vector<int> planes;  // empty = all planes
  int opt = -1;             // -1 = best instruction set, 0 = C, 1 = SSE2, 2 = AVX2, 3 = AVX-512, 4 = NEON
  bool offsets = false;     // search the grid offset of every period and report period, offset and contrast
  int mode = 0;             // 0 = activity-normalised gradient (FFmpeg), 1 = steps in flat areas
  double flat = 3.0;        // mode 1: flatness limit on both sides of a step, in 8-bit code values
};

inline Params buildParams(const Args& a) {
  Params p;
  p.period_min = a.i("period_min", 3);
  p.period_max = a.i("period_max", 24);
  p.planes = a.ints("planes");
  p.opt = a.i("opt", -1);
  p.offsets = a.b("offsets", false);
  p.mode = a.i("mode", 0);
  p.flat = a.f("flat", 3.0);

  auto bad = [](const std::string& m) { throw std::runtime_error("BlockDetect: " + m); };
  if (p.period_min < 2 || p.period_min > 32) bad("period_min must be between 2..32.");
  if (p.period_max < 2 || p.period_max > 64) bad("period_max must be between 2..64.");
  if (p.period_max < p.period_min) bad("period_max must not be smaller than period_min.");
  if (p.opt < -1 || p.opt > 4) bad("opt must be between -1..4.");
  if (p.mode < 0 || p.mode > 1) bad("mode must be 0 or 1.");
  if (!(p.flat > 0.0 && p.flat <= 255.0)) bad("flat must be greater than 0 and at most 255.");
  return p;
}

// Error text for an opt the CPU cannot run.
inline std::string optError(int opt) {
  static const char* const need[5] = {"", "SSE2", "AVX2", "AVX512F", "an ARM64 CPU (NEON)"};
  return "BlockDetect: opt=" + std::to_string(opt) + " requires " + need[opt > 0 && opt < 5 ? opt : 0] + ".";
}

}  // namespace bd
