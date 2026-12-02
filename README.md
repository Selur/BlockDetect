## Description

Determines blockiness of frames by adding frame properties. One plugin file for AviSynth+ and VapourSynth.

Based on Remco Muijs and Ihor Kirenko: "A no-reference blocking artifact measure for adaptive video processing." 2005 13th European signal processing conference. (http://www.eurasip.org/Proceedings/Eusipco/Eusipco2005/defevent/papers/cr1042.pdf)

The measure is a port of [the FFmpeg filter blockdetect](https://ffmpeg.org/ffmpeg-filters.html#blockdetect-1), computed per frame (FFmpeg keeps adding the column sums of all previous frames). Version 2 adds a search for the grid offset, the period and offset of the best grid per direction with their contrast, and a second measure for steps in flat areas.

### Requirements

- AviSynth+ 3.7.3 or later (frame properties), or VapourSynth R55 or later (API 4).

### Usage

AviSynth+:

```
BlockDetect(clip input, int "period_min", int "period_max", int[] "planes", int "opt", bool "offsets", int "mode", float "flat")
```

VapourSynth:

```
blockdetect.BlockDetect(vnode clip[, int period_min, int period_max, int[] planes, int opt, bint offsets, int mode, float flat])
```

### Parameters

- input / clip\
    A clip to process.\
    It must be in planar format: Y/Gray, YUV(A) or RGB(A), 8..16-bit integer or 32-bit float.

- period_min, period_max\
    Range of grid periods (block sizes) that are searched.\
    period_min must be between 2..32.\
    period_max must be between 2..64 and not smaller than period_min.\
    Default: period_min = 3, period_max = 24.

- planes\
    Sets which planes will be processed.\
    Default: all planes.

- opt\
    Sets which cpu optimizations to use. All of them give exactly the same values.\
    -1: Auto-detect.\
    0: Use C++ code.\
    1: Use SSE2 code.\
    2: Use AVX2 code.\
    3: Use AVX-512 code.\
    4: Use NEON code (ARM64).\
    Default: -1.

- offsets\
    true: every period is searched at every grid offset, and the best grid of each direction is reported (see Frame properties).\
    false: the grid is assumed to start at the frame edge (offset 0), as in FFmpeg; only `blockiness_...` is set.\
    Default: false.

- mode\
    0: Activity-normalised gradient of FFmpeg: the step at a position over the summed steps of its six neighbours, averaged at the grid positions (with the larger of the two neighbouring positions) against all other positions.\
    1: Steps in flat areas: the step across a position where both sides are flat (see `flat`), averaged at the grid positions against the positions half a period inside the blocks. The image edges are left out.\
    Default: 0.

- flat\
    mode=1 only: largest difference (8-bit scale, scaled to the bit depth; for float divided by 255) between the two samples on each side of a step for that step to count.\
    Default: 3.0.

### Frame properties

Plane letters: `y`, `u`, `v`, `a`, or `r`, `g`, `b`, `a` for RGB.

- `blockiness_<plane>` (float): the largest ratio of grid positions to other positions over all periods (and offsets), both directions. 1.0 means no grid; larger values mean stronger blocking.

With `offsets=true` also, per direction `h` (vertical block edges, searched along the columns) and `v` (horizontal block edges, searched along the rows):

- `blockiness_<plane>_<dir>` (float): the ratio of the best grid of that direction.
- `block_period_<plane>_<dir>` (int): its period, 0 if no period gives a ratio.
- `block_offset_<plane>_<dir>` (int): its offset: block edges lie between the positions x and x + 1 with (x + offset) % period == period - 1. A source cropped by c pixels after encoding (8 pixel blocks) shows offset c % 8.
- `block_contrast_<plane>_<dir>` (float): the ratio at the best offset over the median ratio of the other offsets of the same period. A real grid stands out from the other offsets; grain and texture give contrasts near 1.

A grid of 8 pixels usually also scores high at 16 and 24 (a subset of its edges). Grain and texture can show a high ratio at some period in one direction, but rarely the same period in both directions.

### Examples

Save the values of `blockiness_y` frame property that are greater than 1.8 to file `log.txt`:

`WriteFileIf(last, "log.txt", """propGetFloat(BlockDetect(), "blockiness_y") > 1.8""", "current_frame")`

VapourSynth, grid of the luma:

```python
c = core.blockdetect.BlockDetect(clip, planes=[0], offsets=True)
p = c.get_frame(0).props
print(p['block_period_y_h'], p['block_offset_y_h'], p['block_contrast_y_h'])
```

### Building

Meson and a C++17 compiler.

```
meson setup build
meson compile -C build
meson test -C build
```

Windows: `build.bat` (clang-cl or MSVC, static runtime). The test of the VapourSynth interface: `python test/test_blockdetect.py build/BlockDetect.dll`.

A wheel for VapourSynth: `pip wheel .` (installs the plugin into `site-packages/vapoursynth/plugins`).
