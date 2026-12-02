// SPDX-License-Identifier: GPL-3.0-only
// VapourSynth (API 4) interface: blockdetect.BlockDetect with the parameters of the AviSynth+ function. Gray, YUV and
// RGB, 8-16 bit integer and 32 bit float.
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "VSHelper4.h"
#include "VapourSynth4.h"
#include "core/blockdetect.hpp"
#include "params.hpp"
#include "props.hpp"
#include "version.hpp"

using namespace bd;

namespace {

struct PlaneJob {
  int index;
  std::unique_ptr<Engine> engine;
  std::string blockiness, ratio[2], period[2], offset[2], contrast[2];
};

struct FilterData {
  VSNode* node = nullptr;
  Params p;
  std::vector<PlaneJob> jobs;
};

class VsArgs : public Args {
 public:
  VsArgs(const VSMap* in, const VSAPI* vsapi) : in_(in), vsapi_(vsapi) {}
  bool has(const char* name) const override { return vsapi_->mapNumElements(in_, name) > 0; }
  int i(const char* name, int def) const override {
    return has(name) ? int(vsapi_->mapGetInt(in_, name, 0, nullptr)) : def;
  }
  double f(const char* name, double def) const override {
    return has(name) ? vsapi_->mapGetFloat(in_, name, 0, nullptr) : def;
  }
  bool b(const char* name, bool def) const override {
    return has(name) ? vsapi_->mapGetInt(in_, name, 0, nullptr) != 0 : def;
  }
  std::vector<int> ints(const char* name) const override {
    std::vector<int> v;
    const int n = vsapi_->mapNumElements(in_, name);
    for (int k = 0; k < n; k++) v.push_back(int(vsapi_->mapGetInt(in_, name, k, nullptr)));
    return v;
  }

 private:
  const VSMap* in_;
  const VSAPI* vsapi_;
};

const VSFrame* VS_CC getFrame(int n, int reason, void* instance, void**, VSFrameContext* ctx, VSCore* core,
                              const VSAPI* vsapi) {
  auto* d = static_cast<FilterData*>(instance);
  if (reason == arInitial) {
    vsapi->requestFrameFilter(n, d->node, ctx);
    return nullptr;
  }
  if (reason != arAllFramesReady) return nullptr;

  const VSFrame* src = vsapi->getFrameFilter(n, d->node, ctx);
  VSFrame* dst = vsapi->copyFrame(src, core);  // planes are shared, only the properties change
  VSMap* props = vsapi->getFramePropertiesRW(dst);
  for (const PlaneJob& j : d->jobs) {
    const PlaneResult r = j.engine->process(vsapi->getReadPtr(src, j.index), vsapi->getStride(src, j.index));
    vsapi->mapSetFloat(props, j.blockiness.c_str(), r.blockiness, maReplace);
    if (!d->p.offsets) continue;
    const Direction* dirs[2] = {&r.h, &r.v};
    for (int k = 0; k < 2; k++) {
      vsapi->mapSetFloat(props, j.ratio[k].c_str(), dirs[k]->ratio, maReplace);
      vsapi->mapSetInt(props, j.period[k].c_str(), dirs[k]->period, maReplace);
      vsapi->mapSetInt(props, j.offset[k].c_str(), dirs[k]->offset, maReplace);
      vsapi->mapSetFloat(props, j.contrast[k].c_str(), dirs[k]->contrast, maReplace);
    }
  }
  vsapi->freeFrame(src);
  return dst;
}

void VS_CC freeFilter(void* instance, VSCore*, const VSAPI* vsapi) {
  auto* d = static_cast<FilterData*>(instance);
  vsapi->freeNode(d->node);
  delete d;
}

void VS_CC create(const VSMap* in, VSMap* out, void*, VSCore* core, const VSAPI* vsapi) {
  auto d = std::make_unique<FilterData>();
  d->node = vsapi->mapGetNode(in, "clip", 0, nullptr);
  auto fail = [&](const std::string& msg) {
    vsapi->mapSetError(out, (msg.rfind("BlockDetect", 0) == 0 ? msg : "BlockDetect: " + msg).c_str());
    vsapi->freeNode(d->node);
  };

  const VSVideoInfo* vi = vsapi->getVideoInfo(d->node);
  const VSVideoFormat& vf = vi->format;
  if (!vsh::isConstantVideoFormat(vi)) return fail("only constant format input is supported.");
  const bool int_ok = vf.sampleType == stInteger && vf.bitsPerSample >= 8 && vf.bitsPerSample <= 16;
  const bool float_ok = vf.sampleType == stFloat && vf.bitsPerSample == 32;
  if (!int_ok && !float_ok) return fail("8-16 bit integer or 32 bit float samples required.");

  try {
    d->p = buildParams(VsArgs(in, vsapi));
    const KernelTable* k = nullptr;
    Isa isa;
    if (!selectKernels(d->p.opt, &k, &isa)) {
      static const char* const need[4] = {"", "SSE2", "AVX2", "AVX512F"};
      throw std::runtime_error("opt=" + std::to_string(d->p.opt) + " requires " +
                               need[d->p.opt > 0 && d->p.opt < 4 ? d->p.opt : 0] + ".");
    }
    const bool rgb = vf.colorFamily == cfRGB;
    const int nplanes = vf.numPlanes;
    std::vector<bool> use(size_t(nplanes), d->p.planes.empty());
    for (int pl : d->p.planes) {
      if (pl < 0 || pl >= nplanes) throw std::runtime_error("plane index out of range");
      if (use[size_t(pl)]) throw std::runtime_error("plane specified twice");
      use[size_t(pl)] = true;
    }
    for (int i = 0; i < nplanes; i++) {
      if (!use[size_t(i)]) continue;
      PlaneJob j;
      j.index = i;
      PlaneFormat f;
      f.bits = vf.bitsPerSample;
      f.fp = vf.sampleType == stFloat;
      f.width = i ? vi->width >> vf.subSamplingW : vi->width;
      f.height = i ? vi->height >> vf.subSamplingH : vi->height;
      j.engine = std::make_unique<Engine>(d->p, f, *k);
      j.blockiness = propName("blockiness", i, rgb);
      for (int dd = 0; dd < 2; dd++) {
        const char dir = dd ? 'v' : 'h';
        j.ratio[dd] = propName("blockiness", i, rgb, dir);
        j.period[dd] = propName("block_period", i, rgb, dir);
        j.offset[dd] = propName("block_offset", i, rgb, dir);
        j.contrast[dd] = propName("block_contrast", i, rgb, dir);
      }
      d->jobs.push_back(std::move(j));
    }
  } catch (const std::exception& ex) {
    return fail(ex.what());
  }

  VSFilterDependency deps[1] = {{d->node, rpStrictSpatial}};
  vsapi->createVideoFilter(out, "BlockDetect", vi, getFrame, freeFilter, fmParallel, deps, 1, d.release(), core);
}

}  // namespace

VS_EXTERNAL_API(void) VapourSynthPluginInit2(VSPlugin* plugin, const VSPLUGINAPI* vspapi) {
  vspapi->configPlugin("io.github.selur.blockdetect", "blockdetect", "BlockDetect " BD_VERSION,
                       VS_MAKE_VERSION(BD_VERSION_MAJOR, BD_VERSION_MINOR), VAPOURSYNTH_API_VERSION, 0, plugin);
  vspapi->registerFunction("BlockDetect",
                           "clip:vnode;period_min:int:opt;period_max:int:opt;planes:int[]:opt;opt:int:opt;"
                           "offsets:int:opt;mode:int:opt;flat:float:opt;",
                           "clip:vnode;", create, nullptr, plugin);
}
