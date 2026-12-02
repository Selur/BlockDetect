#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""VapourSynth checks of BlockDetect: every instruction set gives the same values in every format, the offset search
finds a synthetic block grid, and invalid arguments are refused.

Usage: python test_blockdetect.py [path/to/plugin]   (without a path the installed or autoloaded plugin is used)
"""
import sys

import numpy as np
import vapoursynth as vs

core = vs.core
if len(sys.argv) > 1:
    core.std.LoadPlugin(sys.argv[1])

failures = 0


def check(ok, what):
    global failures
    if not ok:
        failures += 1
        print('FAIL', what)


def synthetic(fmt, width=256, height=144, frames=3, grid=None, seed=1):
    """Smooth random texture with noise; grid=(period, x0, y0) adds a step at x % period == x0, y % period == y0."""
    clip = core.std.BlankClip(width=width, height=height, format=fmt, length=frames)

    def fill(n, f):
        out = f.copy()
        for p in range(out.format.num_planes):
            a = np.asarray(out[p])
            h, w = a.shape
            yy, xx = np.mgrid[0:h, 0:w]
            noise = np.random.default_rng(seed + 10 * n + p).normal(0, 0.01, (h, w))  # same pixels on every request
            base = 0.5 + 0.2 * np.sin(xx / 17.0 + n) * np.cos(yy / 23.0) + noise
            if grid:
                period, x0, y0 = grid
                base += 0.03 * (((xx - x0 - 1) // period) % 2) + 0.03 * (((yy - y0 - 1) // period) % 2)
            base = np.clip(base, 0.0, 1.0)
            if out.format.sample_type == vs.FLOAT:
                a[...] = base.astype(np.float32)
            else:
                a[...] = np.round(base * ((1 << out.format.bits_per_sample) - 1)).astype(a.dtype)
        return out

    return core.std.ModifyFrame(clip, clip, fill)


def props(clip):
    out = []
    for n in range(clip.num_frames):
        with clip.get_frame(n) as f:
            out.append({k: v for k, v in f.props.items() if k.startswith('block')})
    return out


def available(opt, clip):
    try:
        core.blockdetect.BlockDetect(clip, opt=opt).get_frame(0)
        return True
    except vs.Error:
        return False


formats = [vs.GRAY8, vs.YUV420P8, vs.YUV420P10, vs.YUV444P16, vs.YUV420PS, vs.RGB24, vs.RGBS]
for fmt in formats:
    clip = synthetic(fmt, width=202, height=118, grid=(8, 3, 2))  # widths off the vector sizes: kernel tails
    for kwargs in ({}, {'offsets': True}, {'offsets': True, 'mode': 1}):
        ref = props(core.blockdetect.BlockDetect(clip, opt=0, **kwargs))
        names = sorted(ref[0])
        prefix = 'blockiness_r' if clip.format.color_family == vs.RGB else 'blockiness_y'
        check(prefix in ref[0], '%s %s: %s missing' % (fmt.name, kwargs, prefix))
        check(('block_period_' + prefix[-1] + '_h' in ref[0]) == bool(kwargs.get('offsets')),
              '%s %s: offset properties' % (fmt.name, kwargs))
        for opt in (-1, 1, 2, 3, 4):
            if not available(opt, clip):
                continue
            got = props(core.blockdetect.BlockDetect(clip, opt=opt, **kwargs))
            check(got == ref, '%s %s opt=%d differs from opt=0' % (fmt.name, kwargs, opt))
    print(fmt.name, 'ok' if not failures else 'checked')

# The grid: steps after x % 8 == 3 and y % 8 == 2 are borders x % 8 == 3, i.e. offset 4 (h) and 5 (v)
# in the convention (x + offset) % period == period - 1.
for mode in (0, 1):
    for x0, y0 in ((7, 7), (3, 2)):
        clip = synthetic(vs.GRAY8, grid=(8, x0, y0))
        p = props(core.blockdetect.BlockDetect(clip, offsets=True, mode=mode, period_min=8, period_max=8))[0]
        want = ((7 - x0) % 8, (7 - y0) % 8)
        got = (p['block_offset_y_h'], p['block_offset_y_v'])
        check(got == want, 'mode %d grid at %d/%d: offsets %s, want %s' % (mode, x0, y0, got, want))
        check(p['block_contrast_y_h'] > 1.5 and p['block_contrast_y_v'] > 1.5,
              'mode %d grid at %d/%d: weak contrast %.3f/%.3f' % (mode, x0, y0, p['block_contrast_y_h'],
                                                                p['block_contrast_y_v']))
    clean = props(core.blockdetect.BlockDetect(synthetic(vs.GRAY8), offsets=True, mode=mode))[0]
    check(clean['block_contrast_y_h'] < 1.5, 'mode %d without grid: contrast %.3f' % (mode, clean['block_contrast_y_h']))
print('grid checks done')

for bad in ({'period_min': 1}, {'period_max': 65}, {'period_min': 9, 'period_max': 8}, {'mode': 2}, {'flat': 0.0},
            {'planes': [3]}, {'planes': [0, 0]}, {'opt': 5}):
    try:
        core.blockdetect.BlockDetect(synthetic(vs.YUV420P8), **bad).get_frame(0)
        check(False, 'accepted %s' % bad)
    except vs.Error:
        pass

print('%d failure(s)' % failures)
sys.exit(1 if failures else 0)
