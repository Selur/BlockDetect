// SPDX-License-Identifier: GPL-3.0-only
// AviSynth+ interface: BlockDetect with the arguments of the 1.x AviSynth+ plugin plus offsets, mode and flat.
// Planar Y, YUV(A) and RGB(A), 8-16 bit integer and 32 bit float. Needs frame properties (interface version 9).
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "avisynth.h"
#include "core/blockdetect.hpp"
#include "params.hpp"
#include "props.hpp"
#include "version.hpp"

using namespace bd;

namespace {

const char* const kSignature = "c[period_min]i[period_max]i[planes]i*[opt]i[offsets]b[mode]i[flat]f";

const int kYuv[4] = {PLANAR_Y, PLANAR_U, PLANAR_V, PLANAR_A};
const int kRgb[4] = {PLANAR_R, PLANAR_G, PLANAR_B, PLANAR_A};

struct PlaneJob {
  int index;
  int avs_plane;
  std::unique_ptr<Engine> engine;
  std::string blockiness, ratio[2], period[2], offset[2], contrast[2];
};

class BlockDetectAvs : public GenericVideoFilter {
 public:
  BlockDetectAvs(PClip child, const Params& p, const KernelTable& k, IScriptEnvironment* env)
      : GenericVideoFilter(child), p_(p) {
    const bool rgb = vi.IsRGB();
    const int n = vi.NumComponents();
    std::vector<bool> use(size_t(n), p.planes.empty());
    for (int pl : p.planes) {
      if (pl < 0 || pl >= n) env->ThrowError("BlockDetect: plane index out of range");
      if (use[size_t(pl)]) env->ThrowError("BlockDetect: plane specified twice");
      use[size_t(pl)] = true;
    }
    for (int i = 0; i < n; i++) {
      if (!use[size_t(i)]) continue;
      PlaneJob j;
      j.index = i;
      j.avs_plane = n == 1 ? PLANAR_Y : (rgb ? kRgb : kYuv)[i];
      PlaneFormat f;
      f.bits = vi.BitsPerComponent();
      f.fp = f.bits == 32;
      const bool sub = !rgb && (i == 1 || i == 2);
      f.width = sub ? vi.width >> vi.GetPlaneWidthSubsampling(PLANAR_U) : vi.width;
      f.height = sub ? vi.height >> vi.GetPlaneHeightSubsampling(PLANAR_U) : vi.height;
      j.engine = std::make_unique<Engine>(p, f, k);
      j.blockiness = propName("blockiness", i, rgb);
      for (int d = 0; d < 2; d++) {
        const char dir = d ? 'v' : 'h';
        j.ratio[d] = propName("blockiness", i, rgb, dir);
        j.period[d] = propName("block_period", i, rgb, dir);
        j.offset[d] = propName("block_offset", i, rgb, dir);
        j.contrast[d] = propName("block_contrast", i, rgb, dir);
      }
      jobs_.push_back(std::move(j));
    }
  }

  PVideoFrame __stdcall GetFrame(int n, IScriptEnvironment* env) override {
    PVideoFrame frame = child->GetFrame(n, env);
    env->MakePropertyWritable(&frame);
    AVSMap* props = env->getFramePropsRW(frame);
    for (const PlaneJob& j : jobs_) {
      const PlaneResult r = j.engine->process(frame->GetReadPtr(j.avs_plane), frame->GetPitch(j.avs_plane));
      env->propSetFloat(props, j.blockiness.c_str(), r.blockiness, PROPAPPENDMODE_REPLACE);
      if (!p_.offsets) continue;
      const Direction* dirs[2] = {&r.h, &r.v};
      for (int d = 0; d < 2; d++) {
        env->propSetFloat(props, j.ratio[d].c_str(), dirs[d]->ratio, PROPAPPENDMODE_REPLACE);
        env->propSetInt(props, j.period[d].c_str(), dirs[d]->period, PROPAPPENDMODE_REPLACE);
        env->propSetInt(props, j.offset[d].c_str(), dirs[d]->offset, PROPAPPENDMODE_REPLACE);
        env->propSetFloat(props, j.contrast[d].c_str(), dirs[d]->contrast, PROPAPPENDMODE_REPLACE);
      }
    }
    return frame;
  }

  int __stdcall SetCacheHints(int cachehints, int frame_range) override {
    (void)frame_range;
    return cachehints == CACHE_GET_MTMODE ? MT_NICE_FILTER : 0;
  }

 private:
  Params p_;
  std::vector<PlaneJob> jobs_;
};

// Named access to the positional AVSValue array, indexed by the signature.
class AvsArgs : public Args {
 public:
  explicit AvsArgs(const AVSValue& a) : a_(a) {}
  bool has(const char* name) const override {
    const int k = index(name);
    return k >= 0 && a_[k].Defined();
  }
  int i(const char* name, int def) const override { return has(name) ? a_[index(name)].AsInt() : def; }
  double f(const char* name, double def) const override { return has(name) ? a_[index(name)].AsFloat() : def; }
  bool b(const char* name, bool def) const override { return has(name) ? a_[index(name)].AsBool() : def; }
  std::vector<int> ints(const char* name) const override {
    std::vector<int> v;
    if (!has(name)) return v;
    const AVSValue& arr = a_[index(name)];
    for (int k = 0; k < arr.ArraySize(); k++) v.push_back(arr[k].AsInt());
    return v;
  }

 private:
  static int index(const char* name) {
    int k = 0;
    for (const char* c = kSignature; *c; k++) {
      if (*c == '[') {
        const char* e = std::strchr(c, ']');
        if (size_t(e - c - 1) == std::strlen(name) && std::strncmp(c + 1, name, size_t(e - c - 1)) == 0) return k;
        c = e + 2;
        if (*c == '*' || *c == '+') c++;
      } else {
        c++;
        if (*c == '*' || *c == '+') c++;
      }
    }
    return -1;
  }
  const AVSValue& a_;
};

AVSValue __cdecl Create(AVSValue a, void*, IScriptEnvironment* env) {
  try {
    env->CheckVersion(9);
  } catch (const AvisynthError&) {
    env->ThrowError("BlockDetect: AviSynth+ 3.7.3 or later is required (frame properties).");
  }
  PClip child = a[0].AsClip();
  const VideoInfo& vi = child->GetVideoInfo();
  if (!vi.IsPlanar()) env->ThrowError("BlockDetect: clip must be in planar format.");
  const int bits = vi.BitsPerComponent();
  if (!((bits >= 8 && bits <= 16) || bits == 32)) env->ThrowError("BlockDetect: 8-16 bit integer or 32 bit float required.");
  Params p;
  try {
    p = buildParams(AvsArgs(a));
  } catch (const std::exception& e) {
    env->ThrowError("%s", e.what());
  }
  const KernelTable* k = nullptr;
  Isa isa;
  if (!selectKernels(p.opt, &k, &isa)) {
    static const char* const need[4] = {"", "SSE2", "AVX2", "AVX512F"};
    env->ThrowError("BlockDetect: opt=%d requires %s.", p.opt, need[p.opt > 0 && p.opt < 4 ? p.opt : 0]);
  }
  return new BlockDetectAvs(child, p, *k, env);
}

}  // namespace

#ifdef _WIN32
#define BD_AVS_EXPORT extern "C" __declspec(dllexport)
#else
#define BD_AVS_EXPORT extern "C" __attribute__((visibility("default")))
#endif

const AVS_Linkage* AVS_linkage = nullptr;

BD_AVS_EXPORT const char* __stdcall AvisynthPluginInit3(IScriptEnvironment* env, const AVS_Linkage* const vectors) {
  AVS_linkage = vectors;
  env->AddFunction("BlockDetect", kSignature, Create, nullptr);
  return "BlockDetect " BD_VERSION;
}
